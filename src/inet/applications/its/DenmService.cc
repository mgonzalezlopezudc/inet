//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/its/DenmService.h"

#include <algorithm>

#include "inet/applications/its/DenmPacket_m.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/packet/Packet.h"
#include "inet/networklayer/geonetworking/GeoNetworkingReq_m.h"
#include "inet/networklayer/geonetworking/ItsPosition.h"
#include "inet/transportlayer/contract/btp/BtpPortTag_m.h"

namespace inet {

Define_Module(DenmService);

const simsignal_t DenmService::denmSubmittedSignal = registerSignal("denmSubmitted");
const simsignal_t DenmService::denmReceivedSignal = registerSignal("denmReceived");
const simsignal_t DenmService::denmExpiredSignal = registerSignal("denmExpired");

DenmService::~DenmService()
{
    socket.close();
    cancelAndDelete(actionTimer);
}

void DenmService::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        position = getModuleFromPar<ItsPosition>(par("positionModule"), this);
        const auto id = par("stationId").intValue();
        const auto tc = par("trafficClass").intValue();
        if (id < 0 || id > UINT32_MAX || tc < 0 || tc > 3)
            throw cRuntimeError("Invalid DENM station ID or traffic class");
        stationId = id;
        trafficClass = tc;
        stationType = par("roadsideUnit").boolValue() ? 15 : 5;
        actionTimer = new cMessage("denmActions");
        WATCH_EXPR("numOriginatedActions", originated.size());
        WATCH_EXPR("numReceivedActions", received.size());
        WATCH_EXPR("nextActionDeadline", actionTimer->isScheduled() ? actionTimer->getArrivalTime().str() : "unscheduled");
    }
    else if (stage == INITSTAGE_LAST) {
        socket.setOutputGate(gate("lowerLayerOut"));
        socket.setCallback(this);
        socket.bind(its::Denm::port);
    }
}

its::DenmActionId DenmService::trigger(const Event& event)
{
    Enter_Method("trigger DENM");
    processExpiredActions();
    if (originated.size() == UINT16_MAX + 1u)
        throw cRuntimeError("DENM action sequence numbers are in use");
    its::DenmActionId actionId;
    do {
        actionId = {stationId, nextSequenceNumber++};
    } while (originated.count(actionId) != 0);
    OriginatedAction action;
    action.denm.actionId = actionId;
    action.denm.detectionTime = position->getTimestamp();
    action.denm.referenceTime = action.denm.detectionTime;
    action.denm.stationType = stationType;
    setEvent(action, event);
    const auto& stored = originated.emplace(actionId, std::move(action)).first->second;
    submit(stored);
    scheduleNextAction();
    return actionId;
}

void DenmService::update(const its::DenmActionId& actionId, const Event& event)
{
    Enter_Method("update DENM");
    auto& stored = findActiveOriginated(actionId);
    const auto timestamp = position->getTimestamp();
    if (timestamp <= stored.denm.referenceTime)
        throw cRuntimeError("A DENM update requires an advancing reference time");
    auto updated = stored;
    updated.denm.detectionTime = updated.denm.referenceTime = timestamp;
    setEvent(updated, event);
    stored = std::move(updated);
    submit(stored);
    scheduleNextAction();
}

void DenmService::cancel(const its::DenmActionId& actionId, simtime_t repetitionInterval, simtime_t repetitionDuration)
{
    Enter_Method("cancel DENM");
    auto& stored = findActiveOriginated(actionId);
    auto cancelled = stored;
    cancelled.denm.detectionTime = cancelled.denm.referenceTime = position->getTimestamp();
    cancelled.denm.cancellation = true;
    cancelled.denm.approachingPath.clear();
    cancelled.pdu = makeShared<its::DenmPacket>(cancelled.denm);
    cancelled.expiration = position->toSimulationTime(cancelled.denm.detectionTime + 1000LL * cancelled.denm.validityDuration);
    configureRepetition(cancelled, repetitionInterval, repetitionDuration);
    stored = std::move(cancelled);
    submit(stored);
    scheduleNextAction();
}

DenmService::OriginatedAction& DenmService::findActiveOriginated(const its::DenmActionId& actionId)
{
    auto found = originated.find(actionId);
    if (found == originated.end() || found->second.expiration <= simTime() || found->second.denm.cancellation)
        throw cRuntimeError("Unknown or inactive DENM action");
    return found->second;
}

void DenmService::setEvent(OriginatedAction& action, const Event& event)
{
    action.denm.eventPosition = event.position;
    action.denm.approachingPath = event.approachingPath;
    action.denm.validityDuration = event.validityDuration;
    action.denm.cause = event.cause;
    action.denm.subCause = event.subCause;
    action.area = event.area;
    action.storeCarryForward = event.storeCarryForward;
    action.pdu = makeShared<its::DenmPacket>(action.denm);
    action.expiration = position->toSimulationTime(action.denm.detectionTime + 1000LL * event.validityDuration);
    if (action.expiration <= simTime())
        throw cRuntimeError("DENM action validity has expired");
    configureRepetition(action, event.repetitionInterval, event.repetitionDuration);
}

void DenmService::configureRepetition(OriginatedAction& action, simtime_t interval, simtime_t duration)
{
    if (interval < SIMTIME_ZERO || duration < SIMTIME_ZERO)
        throw cRuntimeError("DENM repetition parameters must be nonnegative");
    action.repetitionInterval = interval;
    action.repeatUntil = std::min(action.expiration, simTime() + duration);
    const auto next = simTime() + interval;
    action.nextRepeat = interval > SIMTIME_ZERO && next < action.repeatUntil ? next : SimTime::getMaxTime();
}

void DenmService::submit(const OriginatedAction& action)
{
    auto packet = new Packet("DENM", action.pdu);
    socket.prepareDatagram(packet, its::Denm::port);
    auto request = packet->addTag<GeoNetworkingReq>();
    request->setGeoBroadcast(true);
    request->setDestination(action.area);
    request->setStoreCarryForward(action.storeCarryForward);
    request->setTrafficClass(trafficClass);
    request->setLifetime(action.expiration - simTime());
    EV_INFO << "Submitted DENM treeId=" << packet->getTreeId() << " action=" << action.denm.actionId.stationId
            << "/" << action.denm.actionId.sequenceNumber << " referenceTime=" << action.denm.referenceTime
            << " ms detectionTime=" << action.denm.detectionTime
            << " ms, " << (action.denm.cancellation ? "cancellation" : "active") << ", expires at " << action.expiration << " s\n";
    emit(denmSubmittedSignal, packet);
    socket.send(packet);
}

void DenmService::handleMessage(cMessage *message)
{
    processExpiredActions();
    if (message == actionTimer) {
        for (auto& [id, action] : originated) {
            if (action.nextRepeat <= simTime()) {
                submit(action);
                const auto next = simTime() + action.repetitionInterval;
                action.nextRepeat = next < action.repeatUntil ? next : SimTime::getMaxTime();
            }
        }
    }
    else
        socket.processMessage(message);
    scheduleNextAction();
}

void DenmService::socketDataArrived(BtpSocket *, Packet *packet, const BtpInd& btp)
{
    std::unique_ptr<Packet> owned(packet);
    const auto geo = packet->findTag<GeoNetworkingInd>();
    if (btp.getInteractive() || btp.getDestinationPort() != its::Denm::port || !geo || !geo->getGeoBroadcast())
        return;
    its::Denm denm;
    simtime_t expiration;
    try {
        denm = its::Denm::decode(packet->peekDataAsBytes()->getBytes());
        // ETSI TS 103 831 V2.3.1, 8.4.2. Compare in ITS milliseconds to
        // discard old messages even when their expiry predates the SimTime range.
        const auto expiresAt = denm.detectionTime + 1000LL * denm.validityDuration;
        if (expiresAt <= position->getTimestamp()) {
            EV_DETAIL << "Ignoring expired DENM treeId=" << packet->getTreeId() << " action=" << denm.actionId.stationId
                    << "/" << denm.actionId.sequenceNumber << "\n";
            return;
        }
        expiration = position->toSimulationTime(expiresAt);
    }
    catch (const cRuntimeError& error) {
        EV_WARN << "Dropping DENM treeId=" << packet->getTreeId() << ": " << error.what() << "\n";
        return;
    }
    const auto current = received.find(denm.actionId);
    // ETSI TS 103 831 V2.3.1, 8.4.2: termination requires a receiver entry.
    if (denm.cancellation && current == received.end()) {
        EV_DETAIL << "Ignoring DENM cancellation treeId=" << packet->getTreeId() << " for unknown action="
                << denm.actionId.stationId << "/" << denm.actionId.sequenceNumber << "\n";
        return;
    }
    if (denm.referenceTime < denm.detectionTime || denm.actionId.stationId == stationId ||
        (current != received.end() && (denm.referenceTime < current->second.denm.referenceTime ||
            denm.detectionTime < current->second.denm.detectionTime ||
            (denm.referenceTime == current->second.denm.referenceTime &&
                denm.detectionTime == current->second.denm.detectionTime &&
                denm.cancellation == current->second.denm.cancellation) ||
            (current->second.denm.cancellation && !denm.cancellation))))
    {
        EV_DETAIL << "Ignoring DENM treeId=" << packet->getTreeId() << " action=" << denm.actionId.stationId
                << "/" << denm.actionId.sequenceNumber << " referenceTime=" << denm.referenceTime
                << " ms detectionTime=" << denm.detectionTime
                << " ms, " << (denm.cancellation ? "cancellation" : "active") << ", due to origin, timestamp, or action state\n";
        return;
    }
    EV_INFO << "Accepted DENM treeId=" << packet->getTreeId() << " action=" << denm.actionId.stationId
            << "/" << denm.actionId.sequenceNumber << " referenceTime=" << denm.referenceTime
            << " ms detectionTime=" << denm.detectionTime
            << " ms, " << (denm.cancellation ? "cancellation" : "active") << ", expires at " << expiration << " s\n";
    received.insert_or_assign(denm.actionId, ReceivedAction{std::move(denm), expiration});
    emit(denmReceivedSignal, packet);
}

void DenmService::processExpiredActions()
{
    for (auto it = originated.begin(); it != originated.end();) {
        if (it->second.expiration <= simTime())
            it = originated.erase(it);
        else
            ++it;
    }
    for (auto it = received.begin(); it != received.end();) {
        if (it->second.expiration <= simTime()) {
            Expiration details(it->first);
            const auto sequence = details.actionId.sequenceNumber;
            EV_INFO << "Expired received DENM action=" << it->first.stationId << "/" << sequence << "\n";
            it = received.erase(it);
            emit(denmExpiredSignal, static_cast<long>(sequence), &details);
        }
        else
            ++it;
    }
}

void DenmService::scheduleNextAction()
{
    auto next = SimTime::getMaxTime();
    for (const auto& [id, action] : originated)
        next = std::min({next, action.expiration, action.nextRepeat});
    for (const auto& [id, action] : received)
        next = std::min(next, action.expiration);
    if (next == SimTime::getMaxTime())
        cancelEvent(actionTimer);
    else if (!actionTimer->isScheduled() || actionTimer->getArrivalTime() != next)
        rescheduleAt(next, actionTimer);
}

} // namespace inet
