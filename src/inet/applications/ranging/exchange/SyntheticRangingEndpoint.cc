//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/ranging/exchange/SyntheticRangingEndpoint.h"

#include <cmath>
#include <limits>
#include <memory>

#include "inet/applications/ranging/SyntheticRangeObservationGroup.h"
#include "inet/clock/base/ClockBase.h"
#include "inet/clock/common/ClockEvent_m.h"
#include "inet/common/Protocol.h"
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

SyntheticRangingEndpoint::~SyntheticRangingEndpoint()
{
    unsubscribeAll();
    cancelAndDelete(deadlineTimer);
    cancelAndDelete(replyTimer);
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
    if (stage == INITSTAGE_LAST) {
        if (gate("radioOut")->getPathEndGate() != radioModule->gate("upperLayerIn") ||
            gate("radioIn")->getPathStartGate() != radioModule->gate("upperLayerOut"))
            throw cRuntimeError("Synthetic ranging requires a directly connected radio");
        return;
    }
    if (stage != INITSTAGE_LOCAL)
        return;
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
        responder <= 0 || responder > UINT16_MAX || requester == responder ||
        !std::isfinite(initiatorClockRate) || initiatorClockRate <= 0 ||
        !std::isfinite(responderClockRate) || responderClockRate <= 0 ||
        !std::isfinite(soundSpeed) || soundSpeed <= 0 || responseTimeout <= SIMTIME_ZERO ||
        turnaround < CLOCKTIME_ZERO || frameId.empty() || referenceId.empty())
        throw cRuntimeError("Invalid synthetic ranging configuration");
    initiator = par("initiator");
    requesterId = requester;
    responderId = responder;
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
           (frame.kind != Kind::REQUEST || frame.turnaroundNs == 0) &&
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
    SyntheticRangeObservationGroup observation(frameId, requestEndTime, {{referenceId, valueM, valid}});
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
}

void SyntheticRangingEndpoint::clearExchange()
{
    cancelEvent(deadlineTimer);
    if (replyTimer->getClock())
        replyTimer->getClockForUpdate()->cancelClockEvent(replyTimer);
    pending = requestEnded = replyPending = awaitingTransmission = false;
    activeTransmission = receptionId = -1;
    completedPacketId = -1;
}

void SyntheticRangingEndpoint::handleMessageWhenUp(cMessage *message)
{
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
        const auto elapsed = CLOCKTIME_AS_SIMTIME(clock->getClockTime() - requestReceptionEndClock);
        if (elapsed < SIMTIME_ZERO)
            throw cRuntimeError("Synthetic ranging responder clock moved backwards");
        encodedTurnaroundNs = elapsed.raw();
        submitFrame({Kind::REPLY, requesterId, responderId, replySequence, encodedTurnaroundNs});
        replyPending = false;
        return;
    }
    if (message->arrivedOn("requestIn")) {
        delete message;
        if (!initiator || pending || awaitingTransmission || activeTransmission != -1 || !canTransmit()) {
            EV_WARN << "Synthetic ranging request could not be submitted" << EV_ENDL;
            return;
        }
        if (nextSequence == UINT64_MAX)
            throw cRuntimeError("Synthetic ranging request sequence exhausted");
        pendingSequence = ++nextSequence;
        pending = true;
        requestEnded = false;
        deadline = simTime() + responseTimeout;
        scheduleAt(deadline, deadlineTimer);
        submitFrame({Kind::REQUEST, requesterId, responderId, pendingSequence, 0});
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
        if (replyPending || awaitingTransmission || activeTransmission != -1)
            return;
        requestReceptionEndClock = completedReceptionEndClock;
        captureGeneration = completedReceptionGeneration;
        replySequence = frame.sequence;
        replyPending = true;
        clock->scheduleClockEventAfter(turnaround, replyTimer);
    }
    else if (initiator && frame.kind == Kind::REPLY && pending && requestEnded &&
             frame.sequence == pendingSequence && simTime() < deadline && captureGeneration == clockGeneration) {
        const auto roundTrip = CLOCKTIME_AS_SIMTIME(completedReceptionStartClock - requestEndClock).dbl();
        const double seconds = roundTrip / initiatorClockRate - (frame.turnaroundNs * 1e-9) / responderClockRate;
        const double distanceM = seconds * soundSpeed / 2;
        if (!std::isfinite(seconds) || seconds < 0 || !std::isfinite(distanceM)) {
            invalidateRequest();
            return;
        }
        cancelEvent(deadlineTimer);
        pending = requestEnded = false;
        publishObservation(true, distanceM);
    }
}

void SyntheticRangingEndpoint::receiveSignal(cComponent *, simsignal_t signal, cObject *object, cObject *details)
{
    if (!isUp())
        return;
    Enter_Method_Silent();
    if (signal == transmissionStartedSignal) {
        if (!awaitingTransmission)
            return;
        const auto transmission = check_and_cast<const ITransmission *>(object);
        if (simTime() != submissionTime)
            throw cRuntimeError("Synthetic ranging radio delayed the submitted transmission");
        if (outgoingKind == Kind::REPLY &&
            (captureGeneration != clockGeneration ||
             CLOCKTIME_AS_SIMTIME(clock->getClockTime() - requestReceptionEndClock).raw() !=
                 static_cast<int64_t>(encodedTurnaroundNs)))
            throw cRuntimeError("Synthetic ranging reply turnaround changed before radio departure");
        activeTransmission = transmission->getId();
        awaitingTransmission = false;
        if (outgoingKind == Kind::REQUEST)
            captureGeneration = clockGeneration;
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
        receptionStartClock = clock->getClockTime();
        receptionGeneration = clockGeneration;
    }
    else if (signal == receptionEndedSignal) {
        const auto reception = check_and_cast<const IReception *>(object);
        if (reception->getTransmission()->getId() == receptionId) {
            const auto packet = dynamic_cast<const Packet *>(details);
            completedPacketId = packet ? packet->getId() : -1;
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
}

void SyntheticRangingEndpoint::handleStopOperation(LifecycleOperation *)
{
    clearExchange();
}

void SyntheticRangingEndpoint::handleCrashOperation(LifecycleOperation *)
{
    clearExchange();
}

} // namespace inet
