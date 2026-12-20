//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/ranging/exchange/SyntheticRangingEndpoint.h"

#include <algorithm>
#include <cmath>
#include <charconv>
#include <limits>
#include <memory>
#include <regex>
#include <set>
#include <sstream>
#include <locale>

#include "inet/applications/ranging/SyntheticRangeObservationGroup.h"
#include "inet/applications/ranging/exchange/FusedPositionEstimate.h"
#include "inet/applications/ranging/exchange/RuntimeRangePositionEstimator.h"
#include "inet/clock/base/ClockBase.h"
#include "inet/clock/common/ClockEvent_m.h"
#include "inet/common/Protocol.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/IReception.h"
#include "inet/physicallayer/wireless/common/contract/packetlevel/ITransmission.h"
#include "inet/physicallayer/wireless/generic/GenericRadio.h"

namespace inet {

using namespace physicallayer;

Define_Module(SyntheticRangingEndpoint);

const simsignal_t SyntheticRangingEndpoint::observationGroupSignal = registerSignal("observationGroup");

static simtime_t checkedClockDifference(clocktime_t later, clocktime_t earlier)
{
    int64_t difference;
    if (__builtin_sub_overflow(CLOCKTIME_AS_SIMTIME(later).raw(), CLOCKTIME_AS_SIMTIME(earlier).raw(), &difference))
        throw cRuntimeError("Synthetic ranging clock difference overflow");
    return SimTime::fromRaw(difference);
}

SyntheticRangingEndpoint::~SyntheticRangingEndpoint()
{
    unsubscribeAll();
    cancelAndDelete(deadlineTimer);
    cancelAndDelete(replyTimer);
    cancelAndDelete(acquisitionTimer);
    cancelAndDelete(uncertaintyExpiryTimer);
}

void SyntheticRangingEndpoint::preDelete(cComponent *root)
{
    if (replyTimer && replyTimer->getClock())
        replyTimer->getClockForUpdate()->cancelClockEvent(replyTimer);
    unsubscribeAll();
    ApplicationBase::preDelete(root);
}

void SyntheticRangingEndpoint::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_TRANSPORT_LAYER) {
        if (informationSelection) {
            auto source = getModuleByPath(par("anchorSelectionModule").stringValue());
            if (source == this || getContainingNode(source) != getContainingNode(this) ||
                !source->hasPar("frameId") || source->par("frameId").stdstringValue() != frameId)
                throw cRuntimeError("Information-based ranging requires a same-node estimate in the anchor frame");
            source->subscribe("positionEstimate", this);
        }
        const auto uncertaintyPath = par("uncertaintyModule").stdstringValue();
        if (!uncertaintyPath.empty()) {
            auto source = getModuleByPath(uncertaintyPath.c_str());
            if (!source || source == this || getContainingNode(source) != getContainingNode(this))
                throw cRuntimeError("Adaptive ranging requires a same-node uncertainty source");
            source->subscribe("positionUncertainty", this);
        }
        const auto path = par("estimatorModule").stdstringValue();
        if (!path.empty()) {
            auto estimator = check_and_cast<RuntimeRangePositionEstimator *>(getModuleByPath(path.c_str()));
            const auto backPath = estimator->par("producerModule").stdstringValue();
            if (!sequential || backPath.empty() || estimator->getModuleByPath(backPath.c_str()) != this ||
                getContainingNode(estimator) != getContainingNode(this) || estimator->getFrameId() != frameId ||
                estimator->getAnchorIds() != getAnchorIds())
                throw cRuntimeError("Invalid synthetic ranging estimator association");
            estimatorModuleId = estimator->getId();
        }
    }
    if (stage == INITSTAGE_LAST) {
        if (gate("radioOut")->getPathEndGate() != radioModule->gate("upperLayerIn") ||
            gate("radioIn")->getPathStartGate() != radioModule->gate("upperLayerOut"))
            throw cRuntimeError("Synthetic ranging requires a directly connected radio");
        return;
    }
    if (stage != INITSTAGE_LOCAL)
        return;
    initiator = par("initiator");
    calibrateResponderRate = par("calibrateResponderRate");
    allowRequestedTurnaround = par("allowRequestedTurnaround");
    if (calibrateResponderRate) {
        const simtime_t shortDelay = par("calibrationTurnaroundShort");
        const simtime_t longDelay = par("calibrationTurnaroundLong");
        if (!initiator || shortDelay <= SIMTIME_ZERO || longDelay <= shortDelay ||
            longDelay >= simtime_t(par("responseTimeout")))
            throw cRuntimeError("Invalid ranging clock calibration timing");
        calibrationShortNs = shortDelay.raw();
        calibrationLongNs = longDelay.raw();
    }
    timestampAtMidpoint = par("timestampAtMidpoint");
    recordRequests = par("recordRequests");
    const auto mode = par("acquisitionMode").stdstringValue();
    sequential = mode == "sequential";
    if (calibrateResponderRate && !sequential)
        throw cRuntimeError("Clock calibration requires sequential acquisition");
    const auto list = par("anchorList").stdstringValue();
    if ((mode != "external" && !sequential) || (!sequential && !list.empty()) || (sequential && !initiator))
        throw cRuntimeError("Invalid synthetic ranging acquisition mode");
    informationSelection = !par("anchorSelectionModule").stdstringValue().empty();
    anchorFailureBackoff = par("anchorFailureBackoff");
    if (anchorFailureBackoff < SIMTIME_ZERO || ((informationSelection || anchorFailureBackoff > SIMTIME_ZERO) && (!sequential || calibrateResponderRate)))
        throw cRuntimeError("Anchor selection and deferral require ordinary sequential ranging");
    if (informationSelection) {
        anchorScoreMaxAge = par("anchorScoreMaxAge");
        anchorRevisitInterval = par("anchorRevisitInterval");
        if (anchorScoreMaxAge <= SIMTIME_ZERO || anchorRevisitInterval <= SIMTIME_ZERO)
            throw cRuntimeError("Invalid anchor selection age or revisit interval");
    }
    if (!par("uncertaintyModule").stdstringValue().empty()) {
        if (!sequential || calibrateResponderRate)
            throw cRuntimeError("Adaptive ranging requires sequential acquisition without paired clock calibration");
        relaxedAnchorInterval = par("relaxedAnchorInterval");
        uncertaintyMaxAge = par("uncertaintyMaxAge");
        uncertaintyLowThreshold = par("uncertaintyLowThreshold");
        uncertaintyHighThreshold = par("uncertaintyHighThreshold");
        if (relaxedAnchorInterval <= simtime_t(par("interAnchorInterval")) || uncertaintyMaxAge <= SIMTIME_ZERO ||
            !std::isfinite(uncertaintyLowThreshold) || !std::isfinite(uncertaintyHighThreshold) ||
            uncertaintyLowThreshold < 0 || uncertaintyHighThreshold <= uncertaintyLowThreshold)
            throw cRuntimeError("Invalid adaptive ranging intervals or uncertainty thresholds");
        uncertaintyExpiryTimer = new cMessage("ranging uncertainty expiry");
        uncertaintyExpiryTimer->setSchedulingPriority(1);
    }
    const auto requester = par("requesterId").intValue();
    const auto responder = par("responderId").intValue();
    initiatorClockRate = par("initiatorClockRate").doubleValue();
    responderClockRate = par("responderClockRate").doubleValue();
    soundSpeed = par("soundSpeed").doubleValueInUnit("mps");
    responseTimeout = par("responseTimeout");
    turnaround = SIMTIME_AS_CLOCKTIME(SimTime(par("turnaround").doubleValueInUnit("s")));
    frameId = par("frameId").stdstringValue();
    referenceId = par("referenceId").stdstringValue();
    if (SimTime::getScaleExp() != -9 || requester <= 0 || requester > UINT16_MAX ||
        (!sequential && (responder <= 0 || responder > UINT16_MAX || requester == responder)) ||
        !std::isfinite(initiatorClockRate) || initiatorClockRate <= 0 ||
        (!sequential && (!std::isfinite(responderClockRate) || responderClockRate <= 0)) ||
        !std::isfinite(soundSpeed) || soundSpeed <= 0 || responseTimeout <= SIMTIME_ZERO ||
        turnaround < CLOCKTIME_ZERO || frameId.empty() || (!sequential && referenceId.empty()))
        throw cRuntimeError("Invalid synthetic ranging configuration");
    requesterId = requester;
    responderId = responder;
    if (sequential) {
        acquisitionStartTime = par("acquisitionStartTime");
        interAnchorInterval = par("interAnchorInterval");
        if (acquisitionStartTime < SIMTIME_ZERO || interAnchorInterval <= SIMTIME_ZERO || list.empty())
            throw cRuntimeError("Invalid synthetic ranging acquisition timing or anchor list");
        std::set<unsigned> ids;
        std::set<std::string> references;
        const std::regex referencePattern("[A-Za-z0-9_-]{1,64}");
        const std::regex ratePattern("[+]?(?:[0-9]+(?:\\.[0-9]*)?|\\.[0-9]+)(?:[eE][+-]?[0-9]+)?");
        size_t begin = 0;
        while (begin < list.size()) {
            const auto end = list.find('\n', begin);
            const auto line = list.substr(begin, end == std::string::npos ? std::string::npos : end - begin);
            const auto comma1 = line.find(',');
            const auto comma2 = comma1 == std::string::npos ? std::string::npos : line.find(',', comma1 + 1);
            if (comma1 == std::string::npos || comma2 == std::string::npos || line.find(',', comma2 + 1) != std::string::npos)
                throw cRuntimeError("Invalid synthetic ranging anchor record");
            const auto idText = line.substr(0, comma1);
            const auto reference = line.substr(comma1 + 1, comma2 - comma1 - 1);
            const auto rateText = line.substr(comma2 + 1);
            unsigned id = 0;
            const auto parsed = std::from_chars(idText.data(), idText.data() + idText.size(), id);
            double rate = 0;
            std::istringstream input(rateText);
            input.imbue(std::locale::classic());
            input >> std::noskipws >> rate;
            if (idText.empty() || parsed.ec != std::errc{} || parsed.ptr != idText.data() + idText.size() ||
                id == 0 || id > UINT16_MAX || id == requesterId || !ids.insert(id).second ||
                !std::regex_match(reference, referencePattern) || !references.insert(reference).second ||
                !std::regex_match(rateText, ratePattern) || !input || !input.eof() || !std::isfinite(rate) || rate <= 0)
                throw cRuntimeError("Invalid synthetic ranging anchor record");
            anchors.push_back({static_cast<uint16_t>(id), reference, rate});
            if (anchors.size() > 64)
                throw cRuntimeError("Too many synthetic ranging anchors");
            if (end == std::string::npos)
                break;
            begin = end + 1;
        }
        const auto longestInterval = uncertaintyExpiryTimer ? relaxedAnchorInterval : interAnchorInterval;
        if (responseTimeout.raw() > (SimTime::getMaxTime().raw() / static_cast<int64_t>(anchors.size())) - longestInterval.raw())
            throw cRuntimeError("Synthetic ranging acquisition round exceeds simulation range");
        acquisitionTimer = new cMessage("ranging acquisition");
        acquisitionTimer->setSchedulingPriority(1);
    }
    radioModule = gate("radioOut")->getPathEndGate()->getOwnerModule();
    auto clockModule = getModuleByPath(par("clockModule").stringValue());
    clock = check_and_cast<ClockBase *>(clockModule);
    if (!dynamic_cast<GenericRadio *>(radioModule) ||
        radioModule->par("separateTransmissionParts").boolValue() ||
        radioModule->par("separateReceptionParts").boolValue() ||
        radioModule->par("allowConcurrentTransmissions").boolValue() ||
        radioModule->par("allowConcurrentReceptions").boolValue() ||
        (clockModule->hasPar("emitClockTimeInterval") && clockModule->par("emitClockTimeInterval").doubleValue() != 0))
        throw cRuntimeError("Synthetic ranging requires a whole-frame radio and a clock without periodic change signals");
    radioModule->subscribe(transmissionStartedSignal, this);
    radioModule->subscribe(transmissionEndedSignal, this);
    radioModule->subscribe(receptionStartedSignal, this);
    radioModule->subscribe(receptionEndedSignal, this);
    clockModule->subscribe(ClockBase::timeChangedSignal, this);
    deadlineTimer = new cMessage("ranging deadline");
    replyTimer = new ClockEvent("ranging reply");
}

std::vector<std::string> SyntheticRangingEndpoint::getAnchorIds() const
{
    std::vector<std::string> ids;
    for (const auto& anchor : anchors)
        ids.push_back(anchor.referenceId);
    std::sort(ids.begin(), ids.end());
    return ids;
}

std::vector<uint8_t> SyntheticRangingEndpoint::encodeFrame(const Frame& frame)
{
    std::vector<uint8_t> bytes{1, static_cast<uint8_t>(frame.kind)};
    const auto append = [&](uint64_t value, int octets) {
        for (int i = octets - 1; i >= 0; --i)
            bytes.push_back(static_cast<uint8_t>(value >> (8 * i)));
    };
    append(frame.requester, 2);
    append(frame.responder, 2);
    append(frame.sequence, 8);
    append(frame.turnaroundNs, 8);
    return bytes;
}

bool SyntheticRangingEndpoint::decodeFrame(const Packet& packet, Frame& frame)
{
    if (packet.hasBitError() || packet.getDataLength() != B(22))
        return false;
    std::vector<uint8_t> bytes;
    try {
        bytes = packet.peekDataAsBytes()->getBytes();
    }
    catch (const cRuntimeError&) {
        return false;
    }
    if (bytes[0] != 1 || (bytes[1] != 1 && bytes[1] != 2))
        return false;
    const auto read = [&](size_t offset, size_t count) {
        uint64_t value = 0;
        for (size_t i = 0; i < count; ++i)
            value = (value << 8) | bytes[offset + i];
        return value;
    };
    frame = {static_cast<Kind>(bytes[1]), static_cast<uint16_t>(read(2, 2)),
             static_cast<uint16_t>(read(4, 2)), read(6, 8), read(14, 8)};
    return frame.requester && frame.responder && frame.requester != frame.responder && frame.sequence &&
           frame.turnaroundNs <= static_cast<uint64_t>(INT64_MAX);
}

bool SyntheticRangingEndpoint::canTransmit() const
{
    const auto radio = check_and_cast<const GenericRadio *>(radioModule);
    return radio->getTransmissionState() == IRadio::TRANSMISSION_STATE_IDLE;
}

void SyntheticRangingEndpoint::submitFrame(const Frame& frame)
{
    auto packet = new Packet(frame.kind == Kind::REQUEST ? "synthetic ranging request" : "synthetic ranging reply",
                             makeShared<BytesChunk>(encodeFrame(frame)));
    packet->addTag<PacketProtocolTag>()->setProtocol(&Protocol::unknown);
    outgoingKind = frame.kind;
    awaitingTransmission = true;
    submissionTime = simTime();
    send(packet, "radioOut");
}

void SyntheticRangingEndpoint::publishObservation(bool valid, double valueM)
{
    if (sequential && (informationSelection || anchorFailureBackoff > SIMTIME_ZERO)) {
        auto& anchor = anchors[anchorIndex];
        if (valid) {
            anchor.lastSuccessfulResponse = simTime();
            anchor.retryAfter = SIMTIME_ZERO;
        }
        else if (anchorFailureBackoff > SIMTIME_ZERO) {
            if (anchorFailureBackoff > SimTime::getMaxTime() - simTime())
                throw cRuntimeError("Anchor retry time exceeds simulation range");
            anchor.retryAfter = simTime() + anchorFailureBackoff;
        }
    }
    simtime_t stamp = requestEndTime;
    if (valid && timestampAtMidpoint && completedReceptionStartTime >= requestStartTime)
        stamp = SimTime::fromRaw(requestStartTime.raw() + (completedReceptionStartTime.raw() - requestStartTime.raw()) / 2);
    SyntheticRangeObservationGroup observation(frameId, stamp, {{referenceId, valueM, valid}});
    if (estimatorModuleId != -1) {
        auto estimator = check_and_cast<RuntimeRangePositionEstimator *>(getSimulation()->getModule(estimatorModuleId));
        estimator->acceptObservationGroup(*this, observation);
    }
    emit(observationGroupSignal, &observation);
}

void SyntheticRangingEndpoint::invalidateRequest()
{
    if (!pending)
        return;
    cancelEvent(deadlineTimer);
    const bool transmitCompleted = requestEnded;
    pending = false;
    requestEnded = false;
    if (transmitCompleted)
        publishObservation(false);
    else
        EV_WARN << "Synthetic ranging request expired before transmission completed" << EV_ENDL;
    advanceAcquisition();
}

void SyntheticRangingEndpoint::advanceAcquisition()
{
    calibrationSecond = false;
    if (!sequential || !isUp())
        return;
    anchorIndex = (anchorIndex + 1) % anchors.size();
    const auto interval = uncertaintyExpiryTimer && !fastAcquisition ? relaxedAnchorInterval : interAnchorInterval;
    if (interval > SimTime::getMaxTime() - simTime())
        throw cRuntimeError("Synthetic ranging acquisition time exceeds simulation range");
    lastAcquisitionCompletion = simTime();
    waitingForNextAnchor = true;
    scheduleAt(simTime() + interval, acquisitionTimer);
}

void SyntheticRangingEndpoint::setFastAcquisition(bool fast)
{
    if (fastAcquisition == fast)
        return;
    fastAcquisition = fast;
    emit(registerSignal("fastAcquisition"), fast ? 1L : 0L);
    // A rise in uncertainty may bring a scheduled acquisition forward. A
    // decrease never postpones an already scheduled request.
    if (fast && waitingForNextAnchor && acquisitionTimer->isScheduled()) {
        const auto earliest = std::max(simTime(), lastAcquisitionCompletion + interAnchorInterval);
        if (earliest < acquisitionTimer->getArrivalTime())
            rescheduleAt(earliest, acquisitionTimer);
    }
}

bool SyntheticRangingEndpoint::selectAnchor()
{
    const bool fresh = informationSelection && selectionEstimateValid &&
        simTime() - selectionEstimateTime <= anchorScoreMaxAge;
    size_t first = anchors.size();
    size_t revisit = anchors.size();
    size_t best = anchors.size();
    simtime_t earliestRetry = SimTime::getMaxTime();
    // Iterate in round-robin order for deterministic tie breaking.
    for (size_t offset = 0; offset < anchors.size(); ++offset) {
        size_t index = (anchorIndex + offset) % anchors.size();
        const auto& anchor = anchors[index];
        if (anchor.retryAfter > simTime()) {
            earliestRetry = std::min(earliestRetry, anchor.retryAfter);
            continue;
        }
        if (first == anchors.size())
            first = index;
        if (!fresh)
            continue;
        if (anchor.lastAttempt < SIMTIME_ZERO || simTime() - anchor.lastAttempt >= anchorRevisitInterval) {
            if (revisit == anchors.size() || anchor.lastAttempt < anchors[revisit].lastAttempt)
                revisit = index;
        }
        // A position snapshot preceding a successful response cannot yet
        // reflect that measurement's contribution to its covariance.
        if (selectionEstimateTime > anchor.lastSuccessfulResponse &&
            (best == anchors.size() || anchor.informationGain > anchors[best].informationGain))
            best = index;
    }
    if (first == anchors.size()) {
        // The acquisition gap has already elapsed; wait for an eligible anchor.
        emit(registerSignal("anchorBackoffWait"), (earliestRetry - simTime()).dbl());
        scheduleAt(earliestRetry, acquisitionTimer);
        return false;
    }
    if (revisit != anchors.size()) {
        anchorIndex = revisit;
        anchorSelectionReason = REVISIT;
    }
    else if (best != anchors.size()) {
        anchorIndex = best;
        anchorSelectionReason = INFORMATION_GAIN;
    }
    else {
        anchorIndex = first;
        anchorSelectionReason = ROUND_ROBIN;
    }
    return true;
}

void SyntheticRangingEndpoint::startRequest()
{
    if (!initiator || pending || awaitingTransmission || activeTransmission != -1 || !canTransmit()) {
        ++acquisitionFailures;
        EV_WARN << "Synthetic ranging request could not be submitted" << EV_ENDL;
        advanceAcquisition();
        return;
    }
    if (sequential) {
        if ((informationSelection || anchorFailureBackoff > SIMTIME_ZERO) && !selectAnchor())
            return;
        auto& anchor = anchors[anchorIndex];
        anchor.lastAttempt = simTime();
        responderId = anchor.responderId;
        referenceId = anchor.referenceId;
        responderClockRate = anchor.clockRate;
    }
    if (nextSequence == UINT64_MAX || responseTimeout > SimTime::getMaxTime() - simTime())
        throw cRuntimeError("Synthetic ranging request sequence or deadline exhausted");
    pendingSequence = ++nextSequence;
    pending = true;
    requestEnded = false;
    deadline = simTime() + responseTimeout;
    scheduleAt(deadline, deadlineTimer);
    submitFrame({Kind::REQUEST, requesterId, responderId, pendingSequence,
                 calibrateResponderRate ? (calibrationSecond ? calibrationLongNs : calibrationShortNs) : 0});
    if (recordRequests)
        emit(registerSignal("requestAnchor"), static_cast<long>(responderId));
    if (informationSelection || anchorFailureBackoff > SIMTIME_ZERO) {
        emit(registerSignal("anchorSelectionReason"), static_cast<long>(anchorSelectionReason));
        if (anchorSelectionReason == INFORMATION_GAIN)
            emit(registerSignal("selectedAnchorGain"), anchors[anchorIndex].informationGain);
    }
}

void SyntheticRangingEndpoint::clearExchange()
{
    calibrationSecond = false;
    cancelEvent(deadlineTimer);
    if (acquisitionTimer)
        cancelEvent(acquisitionTimer);
    if (uncertaintyExpiryTimer)
        cancelEvent(uncertaintyExpiryTimer);
    waitingForNextAnchor = false;
    if (replyTimer->getClock())
        replyTimer->getClockForUpdate()->cancelClockEvent(replyTimer);
    pending = requestEnded = replyPending = awaitingTransmission = false;
    activeTransmission = receptionId = -1;
    completedPacketId = -1;
}

void SyntheticRangingEndpoint::handleMessageWhenUp(cMessage *message)
{
    if (message == acquisitionTimer) {
        waitingForNextAnchor = false;
        startRequest();
        return;
    }
    if (message == uncertaintyExpiryTimer) {
        setFastAcquisition(true);
        return;
    }
    if (message == deadlineTimer) {
        invalidateRequest();
        return;
    }
    if (message == replyTimer) {
        if (!replyPending || captureGeneration != clockGeneration) {
            replyPending = false;
            return;
        }
        if (!canTransmit()) {
            replyPending = false;
            EV_WARN << "Synthetic ranging responder radio is unavailable" << EV_ENDL;
            return;
        }
        const auto elapsed = checkedClockDifference(clock->getClockTime(), requestReceptionEndClock);
        if (elapsed < SIMTIME_ZERO)
            throw cRuntimeError("Synthetic ranging responder clock moved backwards");
        encodedTurnaroundNs = elapsed.raw();
        submitFrame({Kind::REPLY, requesterId, responderId, replySequence, encodedTurnaroundNs});
        replyPending = false;
        return;
    }
    if (message->arrivedOn("requestIn")) {
        delete message;
        if (sequential)
            ++acquisitionFailures;
        else
            startRequest();
        return;
    }
    if (message->arrivedOn("radioIn")) {
        receivePacket(check_and_cast<Packet *>(message));
        return;
    }
    throw cRuntimeError("Unexpected synthetic ranging message");
}

void SyntheticRangingEndpoint::handleMessageWhenDown(cMessage *message)
{
    delete message;
}

void SyntheticRangingEndpoint::receivePacket(Packet *packet)
{
    const std::unique_ptr<Packet> owner(packet);
    Frame frame{};
    const bool correlated = completedPacketId == packet->getId();
    completedPacketId = -1;
    if (correlated && simTime() != completedReceptionEndTime)
        throw cRuntimeError("Synthetic ranging radio delayed the completed reception");
    if (!correlated || !decodeFrame(*packet, frame) || frame.requester != requesterId || frame.responder != responderId ||
        completedReceptionGeneration != clockGeneration)
        return;
    if (!initiator && frame.kind == Kind::REQUEST) {
        if (frame.turnaroundNs && !allowRequestedTurnaround)
            return;
        if (replyPending || awaitingTransmission || activeTransmission != -1)
            return;
        requestReceptionEndClock = completedReceptionEndClock;
        captureGeneration = completedReceptionGeneration;
        replySequence = frame.sequence;
        replyPending = true;
        const clocktime_t delay = frame.turnaroundNs ? SIMTIME_AS_CLOCKTIME(SimTime::fromRaw(frame.turnaroundNs)) : turnaround;
        clock->scheduleClockEventAfter(delay, replyTimer);
    }
    else if (initiator && frame.kind == Kind::REPLY && pending && requestEnded &&
             frame.sequence == pendingSequence && simTime() < deadline && captureGeneration == clockGeneration) {
        const auto roundTrip = checkedClockDifference(completedReceptionStartClock, requestEndClock).dbl();
        if (calibrateResponderRate && !calibrationSecond) {
            calibrationFirstRoundTrip = roundTrip;
            calibrationFirstTurnaround = frame.turnaroundNs * 1e-9;
            cancelEvent(deadlineTimer);
            pending = requestEnded = false;
            calibrationSecond = true;
            if (!sequential || interAnchorInterval > SimTime::getMaxTime() - simTime())
                throw cRuntimeError("Clock calibration requires sequential acquisition");
            scheduleAt(simTime() + interAnchorInterval, acquisitionTimer);
            return;
        }
        if (calibrateResponderRate) {
            const double deltaTurnaround = frame.turnaroundNs * 1e-9 - calibrationFirstTurnaround;
            const double deltaRoundTrip = (roundTrip - calibrationFirstRoundTrip) / initiatorClockRate;
            const double estimatedRate = deltaTurnaround / deltaRoundTrip;
            if (!std::isfinite(estimatedRate) || estimatedRate <= 0 || deltaTurnaround <= 0 || deltaRoundTrip <= 0) {
                invalidateRequest();
                return;
            }
            responderClockRate = estimatedRate;
            calibrationSuccesses++;
            emit(registerSignal("clockRateEstimate"), estimatedRate);
        }
        const double seconds = roundTrip / initiatorClockRate - (frame.turnaroundNs * 1e-9) / responderClockRate;
        const double distanceM = seconds * soundSpeed / 2;
        if (!std::isfinite(seconds) || seconds < 0 || !std::isfinite(distanceM)) {
            invalidateRequest();
            return;
        }
        cancelEvent(deadlineTimer);
        pending = requestEnded = false;
        publishObservation(true, distanceM);
        advanceAcquisition();
    }
}

void SyntheticRangingEndpoint::receiveSignal(cComponent *, simsignal_t signal, cObject *object, cObject *details)
{
    if (!isUp())
        return;
    Enter_Method_Silent();
    if (informationSelection && signal == registerSignal("positionEstimate")) {
        const auto estimate = check_and_cast<const FusedPositionEstimate *>(object);
        selectionEstimateValid = false;
        const auto& gains = estimate->getRangeInformationGains();
        if (estimate->getFrameId() != frameId || estimate->getTimestamp() > simTime() ||
            estimate->getTimestamp() < SIMTIME_ZERO || gains.size() != anchors.size())
            return;
        for (auto& anchor : anchors) {
            auto gain = gains.find(anchor.referenceId);
            if (gain == gains.end() || !std::isfinite(gain->second) || gain->second < 0)
                return;
            anchor.informationGain = gain->second;
        }
        selectionEstimateTime = estimate->getTimestamp();
        selectionEstimateValid = true;
    }
    else if (signal == transmissionStartedSignal) {
        if (!awaitingTransmission)
            return;
        const auto transmission = check_and_cast<const ITransmission *>(object);
        if (simTime() != submissionTime)
            throw cRuntimeError("Synthetic ranging radio delayed the submitted transmission");
        if (outgoingKind == Kind::REPLY &&
            (captureGeneration != clockGeneration ||
             checkedClockDifference(clock->getClockTime(), requestReceptionEndClock).raw() !=
                 static_cast<int64_t>(encodedTurnaroundNs)))
            throw cRuntimeError("Synthetic ranging reply turnaround changed before radio departure");
        activeTransmission = transmission->getId();
        awaitingTransmission = false;
        if (outgoingKind == Kind::REQUEST) {
            captureGeneration = clockGeneration;
            requestStartTime = simTime();
        }
    }
    else if (signal == transmissionEndedSignal) {
        const auto transmission = check_and_cast<const ITransmission *>(object);
        if (transmission->getId() != activeTransmission)
            return;
        activeTransmission = -1;
        if (outgoingKind == Kind::REQUEST && pending) {
            if (simTime() >= deadline) {
                invalidateRequest();
                return;
            }
            requestEndTime = simTime();
            requestEndClock = clock->getClockTime();
            requestEnded = true;
            if (captureGeneration != clockGeneration)
                invalidateRequest();
        }
    }
    else if (signal == receptionStartedSignal) {
        const auto reception = check_and_cast<const IReception *>(object);
        completedPacketId = -1;
        receptionId = reception->getTransmission()->getId();
        receptionStartTime = simTime();
        receptionStartClock = clock->getClockTime();
        receptionGeneration = clockGeneration;
    }
    else if (signal == receptionEndedSignal) {
        const auto reception = check_and_cast<const IReception *>(object);
        if (reception->getTransmission()->getId() == receptionId) {
            const auto packet = dynamic_cast<const Packet *>(details);
            completedPacketId = packet ? packet->getId() : -1;
            completedReceptionStartTime = receptionStartTime;
            completedReceptionStartClock = receptionStartClock;
            completedReceptionEndClock = clock->getClockTime();
            completedReceptionEndTime = simTime();
            completedReceptionGeneration = receptionGeneration;
            receptionId = -1;
        }
    }
}

void SyntheticRangingEndpoint::receiveSignal(cComponent *, simsignal_t signal, const SimTime&, cObject *)
{
    if (signal != ClockBase::timeChangedSignal || !isUp() || getSimulation()->getContextType() != CTX_EVENT)
        return;
    Enter_Method_Silent();
    ++clockGeneration;
    if (replyPending) {
        clock->cancelClockEvent(replyTimer);
        replyPending = false;
    }
    if (pending && requestEnded)
        invalidateRequest();
}

void SyntheticRangingEndpoint::handleStartOperation(LifecycleOperation *)
{
    if (sequential) {
        anchorIndex = 0;
        selectionEstimateValid = false;
        for (auto& anchor : anchors) {
            anchor.lastAttempt = -1;
            anchor.lastSuccessfulResponse = -1;
            anchor.retryAfter = SIMTIME_ZERO;
        }
        fastAcquisition = true;
        waitingForNextAnchor = false;
        if (uncertaintyExpiryTimer)
            emit(registerSignal("fastAcquisition"), 1L);
        if (startedOnce && interAnchorInterval > SimTime::getMaxTime() - simTime())
            throw cRuntimeError("Synthetic ranging restart exceeds simulation range");
        scheduleAt(std::max(acquisitionStartTime, simTime() + (startedOnce ? interAnchorInterval : SIMTIME_ZERO)), acquisitionTimer);
        startedOnce = true;
    }
}

void SyntheticRangingEndpoint::receiveSignal(cComponent *, simsignal_t signal, double value, cObject *)
{
    if (!uncertaintyExpiryTimer || signal != registerSignal("positionUncertainty") || !isUp())
        return;
    Enter_Method_Silent();
    cancelEvent(uncertaintyExpiryTimer);
    if (!std::isfinite(value) || value < 0) {
        setFastAcquisition(true);
        return;
    }
    if (uncertaintyMaxAge > SimTime::getMaxTime() - simTime())
        throw cRuntimeError("Adaptive ranging feedback expiry exceeds simulation range");
    scheduleAt(simTime() + uncertaintyMaxAge, uncertaintyExpiryTimer);
    if (value >= uncertaintyHighThreshold)
        setFastAcquisition(true);
    else if (value <= uncertaintyLowThreshold)
        setFastAcquisition(false);
}

void SyntheticRangingEndpoint::finish()
{
    recordScalar("acquisitionFailures", acquisitionFailures);
    if (calibrateResponderRate)
        recordScalar("calibrationSuccesses", calibrationSuccesses);
}

void SyntheticRangingEndpoint::handleStopOperation(LifecycleOperation *)
{
    clearExchange();
    if (estimatorModuleId != -1)
        check_and_cast<RuntimeRangePositionEstimator *>(getSimulation()->getModule(estimatorModuleId))->withdraw(*this);
}

void SyntheticRangingEndpoint::handleCrashOperation(LifecycleOperation *)
{
    clearExchange();
    if (estimatorModuleId != -1)
        check_and_cast<RuntimeRangePositionEstimator *>(getSimulation()->getModule(estimatorModuleId))->withdraw(*this);
}

} // namespace inet
