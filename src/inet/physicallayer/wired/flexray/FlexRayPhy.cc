//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/physicallayer/wired/flexray/FlexRayPhy.h"

#include "inet/common/ProtocolTag_m.h"
#include "inet/common/Simsignals.h"
#include "inet/common/lifecycle/ModuleOperations.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/flexray/FlexRayFrameSerializer.h"
#include "inet/linklayer/flexray/FlexRayProtocol.h"

namespace inet::flexray {

Define_Module(FlexRayPhy);

// PS10 §3.2 and Appendix A.
static constexpr int MICROTICKS_PER_BIT = 4;
static constexpr int CHANNEL_IDLE_BITS = 11;
static constexpr int FRAME_THRESHOLD_BITS = 80;

static bool decodeBytes(const FlexRayWireSignal& signal, int byteCount, std::vector<uint8_t>& bytes)
{
    const auto& bits = signal.bits;
    int bit = signal.tssBits;
    if (signal.tssBits <= 0 || static_cast<int>(bits.size()) < bit + 1 + 10 * byteCount)
        return false;
    if (std::find(bits.begin(), bits.begin() + bit, true) != bits.begin() + bit || !bits[bit++])
        return false;
    for (int i = 0; i < byteCount; i++) {
        if (!bits[bit++] || bits[bit++])
            return false;
        uint8_t byte = 0;
        for (int j = 0; j < 8; j++)
            byte = (byte << 1) | bits[bit++];
        bytes.push_back(byte);
    }
    return true;
}

void FlexRayPhy::encodeFrame(FlexRayWireSignal& signal, const std::vector<uint8_t>& bytes, int tssBits, bool dynamic)
{
    // PS10 §§3.2.1.1 and 3.2.2: TSS, FSS, BSS and FES are outside the CRC.
    signal.tssBits = tssBits;
    signal.dynamic = dynamic;
    signal.bits.assign(tssBits, false);
    signal.bits.push_back(true);
    for (auto byte : bytes) {
        signal.bits.push_back(true);
        signal.bits.push_back(false);
        for (int bit = 7; bit >= 0; bit--)
            signal.bits.push_back(byte & (1U << bit));
    }
    signal.frameEndBit = signal.bits.size();
    signal.bits.push_back(false);
    signal.bits.push_back(true);
    if (dynamic)
        signal.bits.push_back(false);
    signal.setBitLength(signal.bits.size());
}

FlexRayPhy::~FlexRayPhy()
{
    cancelAndDelete(wireTimer);
    cancelAndDelete(txEndTimer);
    cancelAndDelete(frameSentTimer);
    cancelAndDelete(idleTimer);
    cancelAndDelete(patternTimer);
    cancelAndDelete(collisionTimer);
}

void FlexRayPhy::initialize(int stage)
{
    OperationalBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        clock.reference(this, "clockModule", true);
        wireTransmissionStartedSignal = registerSignal("wireTransmissionStarted");
        wireTransmissionEndedSignal = registerSignal("wireTransmissionEnded");
        wireReceptionStartedSignal = registerSignal("wireReceptionStarted");
        wireReceptionUpdatedSignal = registerSignal("wireReceptionUpdated");
        frameTransmissionStartedSignal = registerSignal("frameTransmissionStarted");
        channelIdleSignal = registerSignal("channelIdle");
        remoteWakeupSignal = registerSignal("remoteWakeup");
        collisionWireLowSignal = registerSignal("collisionWireLow");
        wireTimer = new cMessage("wireTimer");
        wireTimer->setSchedulingPriority(-10);
        txEndTimer = new cMessage("txEndTimer");
        txEndTimer->setSchedulingPriority(-10);
        frameSentTimer = new cMessage("frameSentTimer");
        frameSentTimer->setSchedulingPriority(-10);
        idleTimer = new cMessage("idleTimer");
        idleTimer->setSchedulingPriority(-9);
        patternTimer = new cMessage("patternTimer");
        patternTimer->setSchedulingPriority(-9);
        collisionTimer = new cMessage("collisionTimer");
        collisionTimer->setSchedulingPriority(-9);
        gate("wire$i")->setDeliverImmediately(true);
        setTxUpdateSupport(true);

        WATCH(driverEnabled);
        WATCH(remoteWakeupLatched);
        WATCH(active);
        WATCH(drivenLow);
        WATCH(transmissionId);
        WATCH_EXPR("numReceptions", receptions.size());
    }
}

bool FlexRayPhy::isInitializeStage(int stage) const
{
    return stage == INITSTAGE_PHYSICAL_LAYER;
}

bool FlexRayPhy::isModuleStartStage(int stage) const
{
    return stage == ModuleStartOperation::STAGE_PHYSICAL_LAYER;
}

bool FlexRayPhy::isModuleStopStage(int stage) const
{
    return stage == ModuleStopOperation::STAGE_PHYSICAL_LAYER;
}

void FlexRayPhy::handleStartOperation(LifecycleOperation *operation)
{
    auto channel = dynamic_cast<cDatarateChannel *>(gate("wire$o")->findTransmissionChannel());
    if (channel == nullptr || channel->getDatarate() != 10000000)
        throw cRuntimeError("FlexRay PHY requires a 10 Mbit/s transmission channel on its wire");
    channel->setMode(cDatarateChannel::MULTI);
    driverEnabled = par("initiallyAwake");
    remoteWakeupLatched = false;
    wakeupDetector.configure(SimTime(4, SIMTIME_US), SimTime(4, SIMTIME_US), SimTime(48, SIMTIME_US));
}

void FlexRayPhy::handleStopOperation(LifecycleOperation *operation)
{
    clearChannel();
}

void FlexRayPhy::handleCrashOperation(LifecycleOperation *operation)
{
    clearChannel();
}

void FlexRayPhy::clearChannel()
{
    if (transmissionId != -1)
        endTransmission(true);
    cancelEvent(wireTimer);
    cancelEvent(idleTimer);
    cancelEvent(patternTimer);
    cancelEvent(collisionTimer);
    receptions.clear();
    active = false;
    drivenLow = false;
    pulseLow = false;
    monitorCollision = false;
    blindUntil = SIMTIME_ZERO;
}

void FlexRayPhy::handleMessageWhenUp(cMessage *message)
{
    if (message == wireTimer)
        examineWire();
    else if (message == txEndTimer)
        endTransmission(false);
    else if (message == frameSentTimer)
        notify(FlexRayPhyEvent::FRAME_SENT, simTime(), CLOCKTIME_ZERO, sentFrame.release());
    else if (message == idleTimer) {
        active = false;
        emit(channelIdleSignal, simTime());
        notify(FlexRayPhyEvent::IDLE, simTime());
    }
    else if (message == patternTimer)
        reportWakeup();
    else if (message == collisionTimer) {
        monitorCollision = false;
        EV_INFO << "Detected collision during wakeup transmission" << endl;
        notify(FlexRayPhyEvent::WAKEUP_COLLISION, lowStart);
    }
    else if (message->arrivedOn("wire$i"))
        receiveWire(check_and_cast<FlexRayWireSignal *>(message));
    else {
        std::unique_ptr<FlexRayPhyCommand> command(check_and_cast<FlexRayPhyCommand *>(message));
        if (command->command == FlexRayPhyCommand::ABORT) {
            if (transmissionId != -1)
                endTransmission(true);
        }
        else if (command->command == FlexRayPhyCommand::ENABLE_DRIVER) {
            driverEnabled = true;
            EV_INFO << "Enabled channel driver" << endl;
            wakeupDetector.reset();
            pulseLow = false;
            cancelEvent(patternTimer);
        }
        else if (command->command == FlexRayPhyCommand::CONFIGURE_WAKEUP) {
            casRxLowMax = command->casRxLowMax;
            if (driverEnabled) {
                wakeupDetector.configure(afterMicroticks(4 * command->wakeupRxLow) - simTime(),
                        afterMicroticks(4 * command->wakeupRxIdle) - simTime(),
                        afterMicroticks(4 * command->wakeupRxWindow) - simTime());
                pulseLow = false;
                cancelEvent(patternTimer);
            }
        }
        else if (command->command == FlexRayPhyCommand::STOP_WAKEUP_MONITOR) {
            monitorCollision = false;
            cancelEvent(collisionTimer);
        }
        else
            startTransmission(*command);
    }
}

void FlexRayPhy::handleMessageWhenDown(cMessage *message)
{
    delete message;
}

simtime_t FlexRayPhy::afterMicroticks(int ticks) const
{
    return clock->computeSimTimeFromClockTime(clock->getClockTime() + ClockTime(25 * ticks, SIMTIME_NS));
}

void FlexRayPhy::startTransmission(FlexRayPhyCommand& command)
{
    if (transmissionId != -1 || !driverEnabled)
        throw cRuntimeError("FlexRay transmission requested while the driver is busy or asleep");
    auto signal = new FlexRayWireSignal(command.command == FlexRayPhyCommand::FRAME ? "flexRayFrame" : "flexRayLow");
    if (command.command == FlexRayPhyCommand::FRAME) {
        auto packet = check_and_cast<Packet *>(command.decapsulate());
        const auto& header = packet->peekAtFront<FlexRayHeader>(B(5));
        if (header->getNonNull()) {
            sentFrame.reset(packet->dup());
        }
        encodeFrame(*signal, packet->peekAllAsBytes()->getBytes(), command.tssBits, command.dynamic);
        packet->clearTags();
        signal->encapsulate(packet);
        // The modeled cPacket length accounts for the complete encoded stream.
        signal->setBitLength(signal->bits.size());
        if (sentFrame != nullptr)
            scheduleAt(afterMicroticks(signal->frameEndBit * MICROTICKS_PER_BIT), frameSentTimer);
        EV_DETAIL << "Transmitting " << (command.dynamic ? "dynamic" : "static")
                  << (header->getNonNull() ? " frame " : " null frame ") << header->getFrameId() << " in cycle "
                  << unsigned(header->getCycleCount()) << ", transmission ID " << signal->getId()
                  << ", encoded length " << signal->getBitLength() << " bits" << endl;
        emit(frameTransmissionStartedSignal, static_cast<long>(header->getFrameId()));
    }
    else
        signal->setBitLength(command.lowBits);
    transmissionId = signal->getId();
    ignoreAfterTx = command.ignoreAfterTx;
    monitorCollision = command.monitorCollision;
    auto end = afterMicroticks(signal->getBitLength() * MICROTICKS_PER_BIT);
    signal->encodingDuration = end - simTime();
    if (command.dynamic)
        end = std::max(end, clock->computeSimTimeFromClockTime(command.stopTime));
    scheduleAt(end, txEndTimer);
    cancelEvent(idleTimer);
    cancelEvent(patternTimer);
    cancelEvent(collisionTimer);
    wakeupDetector.reset();
    drivenLow = false;
    pulseLow = false;
    active = false;
    for (auto& [id, reception] : receptions)
        reception.lost = true;
    signal->setDuration(end - simTime());
    emit(wireTransmissionStartedSignal, signal);
    send(signal, SendOptions().transmissionId(transmissionId).duration(end - simTime()), "wire$o");
}

void FlexRayPhy::endTransmission(bool shorten)
{
    if (shorten && txEndTimer->getArrivalTime() >= simTime()) {
        EV_DETAIL << "Shortening transmission ID " << transmissionId << endl;
        auto update = new FlexRayWireSignal("flexRayShortening");
        send(update, SendOptions().finishTx(transmissionId), "wire$o");
        cancelEvent(txEndTimer);
    }
    cancelEvent(frameSentTimer);
    sentFrame.reset();
    emit(wireTransmissionEndedSignal, transmissionId);
    transmissionId = -1;
    // PS10 §3.2.5. The assumed high interval contributes to the delimiter.
    blindUntil = afterMicroticks(ignoreAfterTx * MICROTICKS_PER_BIT);
    rescheduleAt(blindUntil, wireTimer);
    scheduleIdle(simTime());
}

simtime_t FlexRayPhy::atBit(const Reception& reception, int bit) const
{
    const auto& signal = *reception.signal;
    return reception.start - signal.encodingOffset + (signal.encodingDuration * bit) / static_cast<int>(signal.bits.size());
}

simtime_t FlexRayPhy::atReferenceStrobe(const Reception& reception) const
{
    // PS10 §§3.2.4, 3.2.6: sample the second BSS bit on the receiving
    // oscillator. Two sample ticks per microtick give eight per nominal bit.
    auto edge = atBit(reception, reception.signal->tssBits + 2);
    ClockTime microtick(25, SIMTIME_NS);
    auto following = clock->computeClockTimeFromSimTime(edge) + microtick;
    auto nextMicrotick = clock->computeSimTimeFromClockTime(following);
    auto period = clock->computeSimTimeFromClockTime(following + microtick) - nextMicrotick;
    auto sample = nextMicrotick - period;
    if (sample < edge)
        sample = nextMicrotick - period / 2;
    if (sample < edge)
        sample = nextMicrotick;
    // The vote takes two samples and the strobe follows four samples later.
    return sample + 3 * period;
}

void FlexRayPhy::receiveWire(FlexRayWireSignal *signal)
{
    auto id = signal->getTransmissionId();
    if (signal->isUpdate()) {
        auto it = receptions.find(id);
        if (it != receptions.end()) {
            it->second.end = simTime() + signal->getRemainingDuration();
            emit(wireReceptionUpdatedSignal, signal);
        }
        delete signal;
    }
    else {
        emit(wireReceptionStartedSignal, signal);
        auto start = simTime();
        auto end = start + signal->getDuration();
        Reception reception{std::unique_ptr<FlexRayWireSignal>(signal), start, end};
        reception.lost = !driverEnabled || transmissionId != -1 || start < blindUntil;
        if (signal->isFrame() && !signal->bits.empty()) {
            // A relayed suffix needs at least one complete TSS bit to start decoding.
            reception.lost |= atBit(reception, signal->tssBits - 1) < start;
            if (!reception.lost)
                reception.referenceTime = atReferenceStrobe(reception);
        }
        for (auto& [otherId, other] : receptions) {
            if (other.end > start && (other.signal->isFrame() || signal->isFrame())) {
                other.corrupted = true;
                reception.corrupted = true;
                EV_DEBUG << "Overlapping transmissions " << otherId << " and " << id << endl;
            }
        }
        receptions.emplace(id, std::move(reception));
    }
    if (!wireTimer->isScheduled() || wireTimer->getArrivalTime() > simTime()) {
        cancelEvent(wireTimer);
        scheduleAt(simTime(), wireTimer);
    }
}

void FlexRayPhy::examineWire()
{
    const auto now = simTime();
    const bool observing = transmissionId == -1 && now >= blindUntil;
    simtime_t next = now < blindUntil ? blindUntil : SimTime::getMaxTime();
    bool wireActive = false;
    bool wireLow = false;
    bool lowPulse = false;
    bool frameActive = false;
    bool endedActivity = false;
    for (auto it = receptions.begin(); it != receptions.end(); ) {
        auto& reception = it->second;
        const auto& signal = *reception.signal;
        if (observing && !reception.lost && signal.isFrame()) {
            auto milestone = [&](simtime_t time, bool& reported) {
                if (reported || time > reception.end)
                    return false;
                if (time > now) {
                    next = std::min(next, time);
                    return false;
                }
                reported = true;
                return true;
            };
            const auto firstBss = signal.tssBits + 1;
            if (milestone(reception.referenceTime, reception.referenceReported) && !reception.corrupted &&
                signal.bits.size() >= static_cast<size_t>(firstBss + 2) && signal.bits[firstBss] && !signal.bits[firstBss + 1]) {
                reception.reference = clock->getClockTime();
                notify(FlexRayPhyEvent::REFERENCE, reception.start, reception.reference);
            }
            if (milestone(atBit(reception, firstBss + 52), reception.headerReported) && !reception.corrupted &&
                signal.bits.size() >= static_cast<size_t>(firstBss + 52) &&
                signal.bits[firstBss + 50] && !signal.bits[firstBss + 51]) {
                std::vector<uint8_t> bytes;
                if (decodeBytes(signal, 5, bytes)) {
                    auto packet = new Packet("flexRayHeader", makeShared<BytesChunk>(bytes));
                    const auto& header = packet->peekAtFront<FlexRayHeader>(B(5));
                    if (header->getHeaderCrc() == computeFlexRayHeaderCrc(*header))
                        notify(FlexRayPhyEvent::HEADER, reception.start, reception.reference, packet);
                    else
                        delete packet;
                }
            }
        }
        if (reception.end <= now) {
            endedActivity |= reception.end == now;
            if (observing && !reception.lost && signal.isFrame())
                completeReception(reception);
            it = receptions.erase(it);
        }
        else {
            next = std::min(next, reception.end);
            wireActive = true;
            lowPulse |= !signal.isFrame();
            frameActive |= signal.isFrame();
            if (observing && monitorCollision && signal.isFrame())
                wireLow |= !getFrameLevel(reception, next);
            ++it;
        }
    }
    if (observing) {
        if (active && !thresholdReported && (wireActive || endedActivity) && thresholdTime <= now) {
            thresholdReported = true;
            notify(FlexRayPhyEvent::THRESHOLD, now);
        }
        observeLowPulse(lowPulse, frameActive);
        using WakeupActivity = FlexRayWakeupDetector::Activity;
        observeWakeup(frameActive ? WakeupActivity::FRAME : lowPulse ? WakeupActivity::LOW : WakeupActivity::IDLE);
        wireLow |= lowPulse;
        if (wireLow != drivenLow) {
            if (monitorCollision)
                emit(collisionWireLowSignal, wireLow);
            if (wireLow) {
                lowStart = now;
                if (monitorCollision)
                    scheduleAt(afterMicroticks(5 * MICROTICKS_PER_BIT), collisionTimer);
            }
            else {
                cancelEvent(collisionTimer);
                notify(FlexRayPhyEvent::LOW_END, lowStart);
            }
            drivenLow = wireLow;
        }
        if (wireActive) {
            if (!active) {
                notify(FlexRayPhyEvent::START, now);
                thresholdTime = afterMicroticks(FRAME_THRESHOLD_BITS * MICROTICKS_PER_BIT);
                thresholdReported = false;
            }
            active = true;
            cancelEvent(idleTimer);
            if (!thresholdReported)
                next = std::min(next, thresholdTime);
        }
        else if (active && !idleTimer->isScheduled())
            scheduleIdle(now);
    }
    if (next != SimTime::getMaxTime())
        scheduleAt(next, wireTimer);
}

bool FlexRayPhy::getFrameLevel(const Reception& reception, simtime_t& next) const
{
    const auto& bits = reception.signal->bits;
    if (bits.empty())
        return true;
    auto elapsed = (simTime() - reception.start + reception.signal->encodingOffset).raw();
    int bit = std::min(static_cast<int>(bits.size()) - 1,
            static_cast<int>(elapsed * bits.size() / reception.signal->encodingDuration.raw()));
    // At an integer-rounded transition choose the new bit.
    while (bit + 1 < static_cast<int>(bits.size()) && atBit(reception, bit + 1) <= simTime())
        bit++;
    bool level = bits[bit];
    for (int i = bit + 1; i < static_cast<int>(bits.size()); i++) {
        if (bits[i] != level) {
            next = std::min(next, atBit(reception, i));
            break;
        }
    }
    return level;
}

void FlexRayPhy::observeLowPulse(bool low, bool frameActive)
{
    if (pulseLow == low)
        return;
    pulseLow = low;
    if (low)
        pulseLowClockStart = clock->getClockTime();
    else if (driverEnabled && !frameActive) {
        // PS10 Figure 3-13 decodes CAS at the end of the low phase, before CHIRP.
        auto duration = clock->getClockTime() - pulseLowClockStart;
        if (duration >= ClockTime(2900, SIMTIME_NS) && duration <= ClockTime(100 * casRxLowMax, SIMTIME_NS))
            notify(FlexRayPhyEvent::CAS, simTime());
    }
}

void FlexRayPhy::observeWakeup(FlexRayWakeupDetector::Activity activity)
{
    auto qualification = wakeupDetector.transition(activity, simTime());
    if (!qualification)
        return;
    if (patternTimer->isScheduled() && patternTimer->getArrivalTime() == simTime())
        reportWakeup();
    cancelEvent(patternTimer);
    if (*qualification != SimTime::getMaxTime())
        scheduleAt(*qualification, patternTimer);
}

void FlexRayPhy::reportWakeup()
{
    if (driverEnabled)
        notify(FlexRayPhyEvent::WAKEUP_PATTERN, simTime());
    else if (!remoteWakeupLatched) {
        remoteWakeupLatched = true;
        EV_DETAIL << "Detected wakeup pattern while the channel driver was asleep" << endl;
        emit(remoteWakeupSignal, 1L);
        notify(FlexRayPhyEvent::REMOTE_WAKEUP, simTime());
    }
}

void FlexRayPhy::completeReception(Reception& reception)
{
    const auto& signal = *reception.signal;
    int wordCount = 0;
    std::vector<uint8_t> prefix;
    if (!reception.corrupted && !signal.hasBitError() && decodeBytes(signal, 5, prefix))
        wordCount = prefix[2] >> 1;
    else {
        EV_DETAIL << "Could not decode header of transmission ID " << signal.getTransmissionId()
                  << (reception.corrupted ? ": overlapping wire activity" : ": invalid wire coding") << endl;
        notify(FlexRayPhyEvent::ERROR, reception.start, reception.reference, nullptr, "coding");
        return;
    }
    const int byteCount = 8 + 2 * wordCount;
    const int fes = signal.tssBits + 1 + 10 * byteCount;
    const int encodedBits = fes + 2 + signal.dynamic;
    std::vector<uint8_t> bytes;
    if (static_cast<int>(signal.bits.size()) != encodedBits || reception.end < atBit(reception, encodedBits) ||
        signal.bits[fes] || !signal.bits[fes + 1] || (signal.dynamic && signal.bits[fes + 2]) ||
        !decodeBytes(signal, byteCount, bytes)) {
        EV_DETAIL << "Could not decode complete frame of transmission ID " << signal.getTransmissionId()
                  << ": invalid encoded length, delimiter, or byte sequence" << endl;
        notify(FlexRayPhyEvent::ERROR, reception.start, reception.reference, nullptr, "coding");
        return;
    }
    auto packet = new Packet("flexRayDecoded", makeShared<BytesChunk>(bytes));
    packet->addTag<PacketProtocolTag>()->setProtocol(&flexrayProtocol);
    EV_DETAIL << "Decoded transmission ID " << signal.getTransmissionId() << " to " << byteCount << " frame bytes" << endl;
    emit(packetReceivedFromLowerSignal, packet);
    notify(FlexRayPhyEvent::DECODED, reception.start, reception.reference, packet);
    if (signal.dynamic)
        notify(FlexRayPhyEvent::DTS, simTime());
}

void FlexRayPhy::scheduleIdle(simtime_t start)
{
    notify(FlexRayPhyEvent::IDLE_START, start);
    rescheduleAt(afterMicroticks(CHANNEL_IDLE_BITS * MICROTICKS_PER_BIT), idleTimer);
}

void FlexRayPhy::notify(FlexRayPhyEvent::Kind kind, simtime_t start, clocktime_t reference, Packet *packet, const char *reason)
{
    auto event = new FlexRayPhyEvent(kind);
    event->start = start;
    event->reference = reference;
    event->reason = reason;
    if (packet != nullptr)
        event->encapsulate(packet);
    send(event, "controllerOut");
}

} // namespace inet::flexray
