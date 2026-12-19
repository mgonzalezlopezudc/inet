// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/linklayer/janus/JanusMac.h"

#include "inet/common/ModuleAccess.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/Simsignals.h"
#include "inet/linklayer/janus/JanusAccess.h"
#include "inet/linklayer/janus/JanusExperiment.h"
#include "inet/linklayer/janus/JanusHeaderSerializer.h"
#include "inet/linklayer/janus/JanusIntervals.h"
#include "inet/linklayer/janus/JanusEmergencyReq_m.h"
#include "inet/linklayer/janus/JanusScheduleReq_m.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/SignalTag_m.h"
#include "inet/physicallayer/wireless/janus/JanusChannelObservation.h"
#include "inet/physicallayer/wireless/janus/JanusPhyProfile.h"

namespace inet::janus {

using namespace physicallayer;
using namespace units::values;

namespace {
constexpr uint64_t observationMask = (1ULL << 26) - 1;
constexpr uint64_t repeatEncoding = (0x80ULL + 35) << 26;
constexpr int repeatIntervalSeconds = 10;
}

Define_Module(JanusMac);

simsignal_t JanusMac::channelPowerSignal = registerSignal("channelPower");
simsignal_t JanusMac::energyBusySignal = registerSignal("energyBusy");
simsignal_t JanusMac::accessBusySignal = registerSignal("accessBusy");
simsignal_t JanusMac::backgroundEstimateSignal = registerSignal("backgroundEstimate");
simsignal_t JanusMac::singleRepeatOutcomeSignal = registerSignal("singleRepeatOutcome");
simsignal_t JanusMac::experimentWakeSignal = registerSignal("experimentWake");
static const simsignal_t decoderPowerSignal = cComponent::registerSignal("decoderPower");

JanusMac::~JanusMac()
{
    unsubscribeAll();
    cancelAndDelete(repeatTimer);
    cancelAndDelete(falseWakeTimer);
    cancelAndDelete(decoderTimer);
    cancelAndDelete(observationTimer);
    delete pendingPacket;
}

void JanusMac::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        provider.reference(gate("packetIn"), true);
        auto module = getModuleFromPar<cModule>(par("radioModule"), this);
        radio = check_and_cast<IRadio *>(module);
        Hz bandwidth(module->par("bandwidth"));
        double backgroundPower = par("backgroundPower");
        if (!std::isfinite(backgroundPower) || backgroundPower <= 0)
            throw cRuntimeError("JANUS backgroundPower must be finite and positive");
        busyThreshold = backgroundPower * std::pow(10, 0.3);
        const char *mode = par("backgroundEstimationMode");
        if (strcmp(mode, "fixed") == 0)
            adaptiveBackground = false;
        else if (strcmp(mode, "adaptive") == 0)
            adaptiveBackground = true;
        else
            throw cRuntimeError("Unknown JANUS backgroundEstimationMode '%s'", mode);
        windowDuration = janusChipDuration(bandwidth, observationChips);
        baselineDuration = janusChipDuration(bandwidth, baselineChips);
        if (windowDuration <= SIMTIME_ZERO || 11 * windowDuration != baselineDuration)
            throw cRuntimeError("Simulation time resolution cannot represent the JANUS slot as 11 observation windows");
        observationTimer = new cMessage("JANUS channel observation");
        // Give same-time receive completion and its gate delivery priority.
        observationTimer->setSchedulingPriority(1);
        module->subscribe(transmissionEndedSignal, this);
        singleRepeatService = par("singleRepeatService");
        experimentWakeReceiver = par("experimentWakeReceiver");
        if (!experimentWakeReceiver && (*par("decoderBatteryModule").stringValue() || simtime_t(par("decoderStartup")) != SIMTIME_ZERO))
            throw cRuntimeError("Decoder startup and battery require experimentWakeReceiver");
        if (experimentWakeReceiver) {
            double probability = par("wakeProbability");
            double detectorPower = par("detectorPower");
            double awakePower = par("awakePower");
            double startupPower = par("startupPower");
            simtime_t startup = par("decoderStartup");
            simtime_t falseWake = par("falseWakeTime");
            if (singleRepeatService || !std::isfinite(probability) || probability < 0 || probability > 1 ||
                !std::isfinite(startupPower) || startupPower < 0 || startup < SIMTIME_ZERO || startup > simtime_t(par("awakeDuration")) ||
                !std::isfinite(detectorPower) || !std::isfinite(awakePower) || detectorPower < 0 || awakePower < detectorPower ||
                simtime_t(par("awakeDuration")) <= SIMTIME_ZERO || (falseWake < SIMTIME_ZERO && falseWake != SimTime(-1)))
                throw cRuntimeError("Invalid receive-only JANUS wake experiment parameters");
            if (*par("decoderBatteryModule").stringValue())
                decoderBattery = getModuleFromPar<power::IEpEnergyStorage>(par("decoderBatteryModule"), this);
            decoderTimer = new cMessage("Decoder power transition");
            // A detection exactly at sleep time extends the existing window.
            decoderTimer->setSchedulingPriority(2);
            if (falseWake >= SIMTIME_ZERO) {
                falseWakeTimer = new cMessage("Spurious JANUS detection");
                scheduleAt(falseWake, falseWakeTimer);
            }
        }
        if (singleRepeatService) {
            if (adaptiveBackground || bandwidth != Hz(4160) || Hz(module->par("centerFrequency")) != Hz(11520) ||
                windowDuration != SimTime(100, SIMTIME_MS) || baselineDuration != SimTime(1100, SIMTIME_MS))
                throw cRuntimeError("JANUS single-repeat service requires fixed sensing and exact initial-band timing");
            repeatTimer = new cMessage("JANUS single-repeat deadline");
            // See ordinary radio events and the final priority-1 observation first.
            repeatTimer->setSchedulingPriority(2);
            module->subscribe(transmissionStartedSignal, this);
        }
        if (adaptiveBackground || singleRepeatService)
            module->subscribe(IRadio::radioModeChangedSignal, this);
    }
    else if (stage == INITSTAGE_LAST && experimentWakeReceiver)
        emit(decoderPowerSignal, par("detectorPower").doubleValue());
}

void JanusMac::handleMessage(cMessage *message)
{
    if (message == observationTimer)
        completeObservation();
    else if (message == repeatTimer)
        handleRepeatTimer();
    else if (message == falseWakeTimer)
        wakeDecoder(true);
    else if (message == decoderTimer)
        updateDecoderPower();
    else
        handleReceivedPacket(check_and_cast<Packet *>(message));
}

void JanusMac::finish()
{
    if (experimentWakeReceiver) {
        const auto awake = previousAwakeTime + (std::min(simTime(), awakeUntil) - awakeSince);
        auto startup = startupTime;
        if (simTime() < decoderReady)
            startup -= decoderReady - simTime();
        const auto energy = (awake - startup).dbl() * par("awakePower").doubleValue() +
                            startup.dbl() * par("startupPower").doubleValue() +
                            (simTime() - awake).dbl() * par("detectorPower").doubleValue();
        recordScalar("decoderStartupTime", startup.dbl(), "s");
        if (decoderBattery)
            recordScalar("decoderResidualEnergy", decoderBattery->getResidualEnergyCapacity().get(), "J");
        recordScalar("experimentReceiverEnergy", energy, "J");
        recordScalar("decoderAwakeTime", awake.dbl(), "s");
        recordScalar("detectedMarkers", detectedMarkers);
        recordScalar("missedMarkers", missedMarkers);
        recordScalar("falseWakes", falseWakes);
        recordScalar("sleepingDrops", sleepingDrops);
    }
    SimpleModule::finish();
}

void JanusMac::updateDecoderPower()
{
    decoderRunning = simTime() < awakeUntil;
    if (decoderRunning)
        rescheduleAt(simTime() < decoderReady ? decoderReady : awakeUntil, decoderTimer);
    emit(decoderPowerSignal, par(!decoderRunning ? "detectorPower" : simTime() < decoderReady ? "startupPower" : "awakePower").doubleValue());
}

void JanusMac::wakeDecoder(bool spurious)
{
    if (decoderBattery && decoderBattery->getResidualEnergyCapacity() <= J(0))
        return;
    const simtime_t duration = par("awakeDuration");
    if (duration > SimTime::getMaxTime() - simTime())
        throw cRuntimeError("JANUS decoder wake interval exceeds simulation time range");
    // Touching intervals also permit a frame spanning the detection instant.
    if (simTime() > awakeUntil) {
        previousAwakeTime += awakeUntil - awakeSince;
        awakeSince = simTime();
    }
    awakeUntil = simTime() + duration;
    if (!decoderRunning) {
        simtime_t startup = par("decoderStartup");
        decoderReady = simTime() + startup;
        startupTime += startup;
    }
    updateDecoderPower();
    if (spurious)
        falseWakes++;
    else
        detectedMarkers++;
    emit(experimentWakeSignal, spurious ? 2L : 1L);
}

bool JanusMac::acceptWhileDutyCycling(const Packet& packet, const JanusHeader& header)
{
    // The marker is a separate baseline. A decoding error is handled by the
    // radio/MAC before this optional detector can classify a valid marker.
    if (experiment::isWakeMarker(header)) {
        const double probability = par("wakeProbability");
        if (probability == 1 || (probability > 0 && getRNG(0)->doubleRand() < probability))
            wakeDecoder(false);
        else {
            missedMarkers++;
            emit(experimentWakeSignal, 0L);
        }
        return false;
    }
    const auto timing = packet.getTag<SignalTimeInd>();
    // Require uninterrupted decoder availability over [start, end).
    if (timing->getStartTime() >= std::max(awakeSince, decoderReady) && timing->getEndTime() <= awakeUntil &&
        (!decoderBattery || decoderBattery->getResidualEnergyCapacity() > J(0)))
        return true;
    sleepingDrops++;
    return false;
}

queueing::IPassivePacketSource *JanusMac::getProvider(const cGate *gate)
{
    return gate == this->gate("packetIn") ? provider.getNullable() : nullptr;
}

void JanusMac::handleCanPullPacketChanged(const cGate *gate)
{
    Enter_Method("handleCanPullPacketChanged");
    if (gate == this->gate("packetIn"))
        acquirePacket();
}

void JanusMac::handlePullPacketProcessed(Packet *, const cGate *, bool)
{
    throw cRuntimeError("JANUS needs whole-packet pulling");
}

void JanusMac::acquirePacket()
{
    if (experimentWakeReceiver && provider.canPullSomePacket())
        throw cRuntimeError("The JANUS wake experiment requires a receive-only node");
    if (phase == REPEAT_OBSERVATION) {
        handleEligibleEmergency();
        return;
    }
    if (phase != IDLE)
        return;
    if (singleRepeatService) {
        if (radio->getRadioMode() != IRadio::RADIO_MODE_RECEIVER || handleEligibleEmergency())
            return;
        phase = ACQUIRING;
        while (auto packet = provider.canPullPacket()) {
            auto request = packet->findTag<JanusScheduleReq>();
            if (request == nullptr) {
                pendingPacket = provider.pullPacket();
                break;
            }
            if (request->getFollowUp() && isMatchingFollowUp(*packet))
                break;
            auto header = validateScheduleRequest(*packet);
            if (header != nullptr && !request->getFollowUp() && !singleRepeat &&
                request->getAnnouncementId() > lastAnnouncementId && header->getScheduleFlag() &&
                (header->getApplicationData() & ~observationMask) == repeatEncoding) {
                lastAnnouncementId = request->getAnnouncementId();
                singleRepeat = SingleRepeat{lastAnnouncementId, header->getApplicationData() & observationMask,
                    header->getClassUserId(), header->getApplicationType(), SIMTIME_ZERO, std::nullopt};
                pendingPacket = provider.pullPacket();
                break;
            }
            auto invalidPacket = provider.pullPacket();
            take(invalidPacket);
            discardPacket(invalidPacket, OTHER_PACKET_DROP);
            // A discarded head may expose an emergency for an armed repeat.
            phase = IDLE;
            if (handleEligibleEmergency())
                return;
            phase = ACQUIRING;
        }
        if (pendingPacket == nullptr) {
            phase = IDLE;
            return;
        }
    }
    else {
        if (!provider.canPullSomePacket())
            return;
        phase = ACQUIRING;
        pendingPacket = provider.pullPacket();
    }
    take(pendingPacket);
    startOrdinaryAccess();
}

void JanusMac::startOrdinaryAccess()
{
    phase = INITIAL_OBSERVATION;
    if (pendingPacket->findTag<JanusEmergencyReq>() != nullptr) {
        transmitPendingPacket();
        return;
    }
    removeExpiredOccupancy();
    observedWindows = 0;
    contentionCount = 1;
    lastBusyEnd.reset();
    if (adaptiveBackground)
        backgroundEstimator.reset();
    if (!adaptiveBackground || radio->getRadioMode() == IRadio::RADIO_MODE_RECEIVER)
        scheduleAfter(windowDuration, observationTimer);
}

void JanusMac::completeObservation()
{
    ASSERT(phase == INITIAL_OBSERVATION || phase == WAITING_FOR_IDLE || phase == CONTENTION || phase == REPEAT_OBSERVATION);
    const bool repeatObservation = phase == REPEAT_OBSERVATION;
    simtime_t end = simTime();
    simtime_t start = end - windowDuration;
    W power = measureJanusChannelPower(*radio, start, end);
    bool initialReady = false;
    if (adaptiveBackground && phase == INITIAL_OBSERVATION) {
        initialReady = backgroundEstimator.addInitialSample(power.get());
        observedWindows++;
        if (!initialReady) {
            emit(channelPowerSignal, power.get());
            scheduleAfter(windowDuration, observationTimer);
            return;
        }
        emit(backgroundEstimateSignal, backgroundEstimator.getEstimate());
    }
    bool energyBusy = adaptiveBackground ? backgroundEstimator.isBusy(power.get()) : power.get() > busyThreshold;
    bool accessBusy = energyBusy || overlapsOccupancy(start, end);
    emit(channelPowerSignal, power.get());
    emit(energyBusySignal, energyBusy);
    emit(accessBusySignal, accessBusy);
    if (repeatObservation && phase != REPEAT_OBSERVATION)
        return;
    if (adaptiveBackground && !initialReady) {
        backgroundEstimator.update(power.get(), energyBusy);
        emit(backgroundEstimateSignal, backgroundEstimator.getEstimate());
    }
    if (accessBusy)
        lastBusyEnd = end;
    removeExpiredOccupancy();

    if (repeatObservation) {
        finalRepeatWindowBusy = accessBusy;
        if (++observedWindows < initialObservationChips / observationChips)
            scheduleAfter(windowDuration, observationTimer);
        return;
    }
    if (phase == INITIAL_OBSERVATION &&
        (adaptiveBackground ? initialReady : ++observedWindows == initialObservationChips / observationChips)) {
        if (accessBusy)
            phase = WAITING_FOR_IDLE;
        else if (canTransmit()) {
            transmitPendingPacket();
            return;
        }
        else
            enterContention();
    }
    else if (phase == WAITING_FOR_IDLE && !accessBusy)
        enterContention();
    else if (phase == CONTENTION) {
        if (accessBusy && !slotBusy) {
            slotBusy = true;
            if (++contentionCount == contentionLimit) {
                if (singleRepeat && !singleRepeat->departure)
                    singleRepeat.reset();
                discardPacket(pendingPacket, CONGESTION);
                pendingPacket = nullptr;
                phase = IDLE;
                acquirePacket();
                return;
            }
        }
        if (++observedWindows == baselineChips / observationChips) {
            if (!slotBusy && canTransmit() && getRNG(0)->doubleRand() < janusAccessProbability(contentionCount)) {
                transmitPendingPacket();
                return;
            }
            observedWindows = 0;
            slotBusy = false;
        }
    }
    scheduleAfter(windowDuration, observationTimer);
}

Ptr<const JanusHeader> JanusMac::validateScheduleRequest(const Packet& packet) const
{
    if (packet.hasBitError() || packet.findTag<JanusEmergencyReq>() != nullptr ||
        packet.getDataLength() != b(64))
        return nullptr;
    auto protocol = packet.findTag<PacketProtocolTag>();
    if (protocol == nullptr || protocol->getProtocol() != &janusProtocol)
        return nullptr;
    auto header = decodeJanusHeader(packet);
    return header != nullptr && header->getVersion() == 3 && computeJanusCrc(*header) == header->getCrc() ? header : nullptr;
}

bool JanusMac::isMatchingFollowUp(const Packet& packet) const
{
    if (!singleRepeat || !singleRepeat->departure)
        return false;
    auto request = packet.findTag<JanusScheduleReq>();
    if (request == nullptr || !request->getFollowUp() || request->getAnnouncementId() != singleRepeat->id)
        return false;
    auto header = validateScheduleRequest(packet);
    return header != nullptr && !header->getScheduleFlag() && header->getApplicationData() == singleRepeat->observation &&
           header->getClassUserId() == singleRepeat->classUserId && header->getApplicationType() == singleRepeat->applicationType;
}

void JanusMac::finishRepeat(SingleRepeatOutcome outcome)
{
    ASSERT(singleRepeat && singleRepeat->departure);
    if (phase == REPEAT_OBSERVATION)
        cancelEvent(observationTimer);
    cancelEvent(repeatTimer);
    singleRepeat.reset();
    emit(singleRepeatOutcomeSignal, static_cast<intval_t>(outcome));
}

bool JanusMac::handleEligibleEmergency()
{
    if (!singleRepeat || !singleRepeat->departure)
        return false;
    auto packet = provider.canPullPacket();
    if (packet == nullptr || packet->findTag<JanusEmergencyReq>() == nullptr ||
        packet->findTag<JanusScheduleReq>() != nullptr)
        return false;
    if (phase == REPEAT_OBSERVATION)
        cancelEvent(observationTimer);
    phase = ACQUIRING;
    pendingPacket = provider.pullPacket();
    take(pendingPacket);
    finishRepeat(REPEAT_EMERGENCY);
    transmitPendingPacket();
    return true;
}

void JanusMac::handleRepeatTimer()
{
    ASSERT(singleRepeat && singleRepeat->departure);
    const auto departure = *singleRepeat->departure;
    if (simTime() < departure) {
        if (phase != IDLE || radio->getRadioMode() != IRadio::RADIO_MODE_RECEIVER)
            finishRepeat(REPEAT_UNAVAILABLE);
        else if (!handleEligibleEmergency()) {
            phase = REPEAT_OBSERVATION;
            observedWindows = 0;
            finalRepeatWindowBusy = false;
            lastBusyEnd.reset();
            scheduleAfter(windowDuration, observationTimer);
            scheduleAt(departure, repeatTimer);
        }
        return;
    }
    ASSERT(simTime() == departure && phase == REPEAT_OBSERVATION);
    if (handleEligibleEmergency())
        return;
    SingleRepeatOutcome outcome;
    if (radio->getRadioMode() != IRadio::RADIO_MODE_RECEIVER || observedWindows != initialObservationChips / observationChips)
        outcome = REPEAT_UNAVAILABLE;
    else if (finalRepeatWindowBusy || !canTransmit())
        outcome = REPEAT_BUSY;
    else {
        auto packet = provider.canPullPacket();
        if (packet != nullptr && isMatchingFollowUp(*packet)) {
            phase = ACQUIRING;
            pendingPacket = provider.pullPacket();
            take(pendingPacket);
            finishRepeat(REPEAT_SENT);
            transmitPendingPacket();
            return;
        }
        outcome = REPEAT_MISSING;
    }
    finishRepeat(outcome);
    phase = IDLE;
    acquirePacket();
}

void JanusMac::enterContention()
{
    phase = CONTENTION;
    observedWindows = 0;
    slotBusy = false;
}

bool JanusMac::canTransmit() const
{
    if (baselineDuration > SimTime::getMaxTime() - simTime())
        throw cRuntimeError("JANUS transmission end exceeds the simulation time range");
    return (!lastBusyEnd || simTime() - *lastBusyEnd >= baselineDuration) &&
           !overlapsOccupancy(simTime(), simTime() + baselineDuration);
}

void JanusMac::transmitPendingPacket()
{
    if (singleRepeatService) {
        if (singleRepeat && !singleRepeat->departure) {
            if (SimTime(repeatIntervalSeconds) + baselineDuration > SimTime::getMaxTime() - simTime()) {
                singleRepeat.reset();
                auto packet = pendingPacket;
                pendingPacket = nullptr;
                discardPacket(packet, OTHER_PACKET_DROP);
                phase = IDLE;
                acquirePacket();
                return;
            }
            singleRepeat->dispatchTime = simTime();
        }
        pendingPacket->removeTagIfPresent<JanusScheduleReq>();
    }
    phase = TRANSMITTING;
    radio->setRadioMode(IRadio::RADIO_MODE_TRANSMITTER);
    if (radio->getRadioMode() != IRadio::RADIO_MODE_TRANSMITTER)
        throw cRuntimeError("JANUS requires zero radio switching delays");
    auto packet = pendingPacket;
    pendingPacket = nullptr;
    send(packet, "radioOut");
}

void JanusMac::receiveSignal(cComponent *, simsignal_t signal, cObject *value, cObject *)
{
    Enter_Method("receiveSignal");
    if (signal == transmissionStartedSignal && phase == TRANSMITTING && singleRepeat && !singleRepeat->departure) {
        auto transmission = check_and_cast<const ITransmission *>(value);
        if (transmission->getStartTime() != singleRepeat->dispatchTime || transmission->getDuration() != baselineDuration)
            throw cRuntimeError("JANUS single-repeat service requires a zero-delay baseline transmission");
        singleRepeat->departure = transmission->getStartTime() + SimTime(repeatIntervalSeconds);
        scheduleAt(*singleRepeat->departure - initialObservationChips / observationChips * windowDuration, repeatTimer);
    }
    else if (signal == transmissionEndedSignal && phase == TRANSMITTING) {
        radio->setRadioMode(IRadio::RADIO_MODE_RECEIVER);
        if (radio->getRadioMode() != IRadio::RADIO_MODE_RECEIVER)
            throw cRuntimeError("JANUS requires zero radio switching delays");
        phase = IDLE;
        acquirePacket();
    }
}

void JanusMac::receiveSignal(cComponent *, simsignal_t signal, intval_t value, cObject *)
{
    Enter_Method("receiveSignal");
    if (signal != IRadio::radioModeChangedSignal)
        return;
    if (phase == REPEAT_OBSERVATION && value != IRadio::RADIO_MODE_RECEIVER) {
        finishRepeat(REPEAT_UNAVAILABLE);
        phase = IDLE;
    }
    else if (singleRepeatService && phase == IDLE && value == IRadio::RADIO_MODE_RECEIVER)
        acquirePacket();
    if (!adaptiveBackground || phase == IDLE || phase == TRANSMITTING || phase == ACQUIRING)
        return;
    cancelEvent(observationTimer);
    phase = INITIAL_OBSERVATION;
    observedWindows = 0;
    contentionCount = 1;
    slotBusy = false;
    backgroundEstimator.reset();
    if (value == IRadio::RADIO_MODE_RECEIVER)
        scheduleAfter(windowDuration, observationTimer);
}

void JanusMac::handleReceivedPacket(Packet *packet)
{
    if (packet->hasBitError()) {
        discardPacket(packet, INCORRECTLY_RECEIVED);
        return;
    }
    auto protocol = packet->findTag<PacketProtocolTag>();
    if (protocol == nullptr || protocol->getProtocol() != &janusProtocol) {
        discardPacket(packet, NO_PROTOCOL_FOUND);
        return;
    }
    auto header = decodeJanusHeader(*packet);
    if (header == nullptr || header->getVersion() != 3 || computeJanusCrc(*header) != header->getCrc()) {
        discardPacket(packet, INCORRECTLY_RECEIVED);
        return;
    }
    if (experimentWakeReceiver && !acceptWhileDutyCycling(*packet, *header)) {
        delete packet;
        return;
    }
    recordOccupancy(*packet, *header);
    send(packet, "packetOut");
}

void JanusMac::discardPacket(Packet *packet, PacketDropReason reason)
{
    PacketDropDetails details;
    details.setReason(reason);
    emit(packetDroppedSignal, packet, &details);
    delete packet;
}

bool JanusMac::overlapsOccupancy(simtime_t begin, simtime_t end) const
{
    return std::any_of(occupiedIntervals.begin(), occupiedIntervals.end(), [=](const auto& interval) {
        return interval.begin < end && begin < interval.end;
    });
}

void JanusMac::removeExpiredOccupancy()
{
    auto expired = std::remove_if(occupiedIntervals.begin(), occupiedIntervals.end(), [](const auto& interval) {
        return interval.end <= simTime();
    });
    occupiedIntervals.erase(expired, occupiedIntervals.end());
}

void JanusMac::recordOccupancy(const Packet& packet, const JanusHeader& header)
{
    auto schedule = decodeJanusSchedule(header);
    if (!schedule || (schedule->repeat && schedule->interval < baselineDuration))
        return;
    auto timing = packet.findTag<SignalTimeInd>();
    if (timing == nullptr)
        throw cRuntimeError("A JANUS schedule requires receive timestamps");
    if (phase == IDLE || phase == TRANSMITTING)
        removeExpiredOccupancy();
    const simtime_t maxTime = SimTime::getMaxTime();
    simtime_t begin = schedule->repeat ? timing->getStartTime() : timing->getEndTime();
    if (schedule->interval > maxTime - begin)
        throw cRuntimeError("JANUS schedule exceeds the simulation time range");
    if (schedule->repeat)
        begin += schedule->interval;
    simtime_t duration = schedule->repeat ? baselineDuration : schedule->interval;
    if (duration > maxTime - begin)
        throw cRuntimeError("JANUS schedule exceeds the simulation time range");
    occupiedIntervals.push_back({begin, begin + duration});
}

} // namespace inet::janus
