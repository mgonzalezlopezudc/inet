// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/maritime/MarineObservationGateway.h"

#include <algorithm>

#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/common/FragmentationTag_m.h"
#include "inet/networklayer/common/L3AddressResolver.h"

namespace inet {

Define_Module(MarineObservationGateway);

const char *const MarineObservationGateway::eventNames[] = {
    "accepted", "malformed", "overflow", "expiredOnArrival", "expiredInQueue",
    "discardedOnStop", "discardedAfterStop", "submitted", "localDrop"
};

static simsignal_t ingressSignal = cComponent::registerSignal("ingress");
static simsignal_t queueLengthSignal = cComponent::registerSignal("queueLength");
static simsignal_t queueWaitSignal = cComponent::registerSignal("queueWait");
static simsignal_t admissionRefusedSignal = cComponent::registerSignal("admissionRefused");

MarineObservationGateway::~MarineObservationGateway()
{
    cancelAndDelete(serviceTimer);
}

void MarineObservationGateway::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        auto payloadLimit = par("maxPayloadBytes").intValue();
        if (payloadLimit < 0 || payloadLimit > MarineObservationCodec::MAX_IPV4_PAYLOAD_BYTES)
            throw cRuntimeError("Invalid maxPayloadBytes");
        maxPayloadBytes = payloadLimit;
        auto configuredMtu = par("egressIpv4Mtu").intValue();
        if (configuredMtu != 0 && (configuredMtu < 68 || configuredMtu > 65535))
            throw cRuntimeError("Observation gateway IPv4 MTU must be between 68 and 65535 bytes");
        egressIpv4Mtu = configuredMtu;
        queueCapacity = par("queueCapacity").intValue();
        queueByteCapacity = par("queueByteCapacity").intValue();
        serviceInterval = marineobservation::readDuration(par("serviceInterval"));
        maxRecordAge = marineobservation::readDuration(par("maxRecordAge"));
        udpOldestFirstInterval = par("udpOldestFirstInterval").intValue();
        if (udpOldestFirstInterval != 0 && (udpOldestFirstInterval < 2 || maxRecordAge <= SIMTIME_ZERO))
            throw cRuntimeError("Deadline ordering requires udpOldestFirstInterval >= 2 and a finite positive maxRecordAge");
        if (queueCapacity <= 0 || queueByteCapacity <= 0 || serviceInterval <= SIMTIME_ZERO ||
            (maxRecordAge != SimTime(-1) && maxRecordAge <= SIMTIME_ZERO))
            throw cRuntimeError("Invalid observation queue, service interval or record age");
        availability = marineobservation::readAvailability(par("availability"));
        serviceTimer = new cMessage("observation service");
        serviceTimer->setSchedulingPriority(1);
        for (int i = 0; i < NUM_EVENTS; i++)
            eventSignals[i] = registerSignal(eventNames[i]);
    }
}

void MarineObservationGateway::handleStartOperation(LifecycleOperation *)
{
    auto inputPort = par("localPort").intValue();
    auto outputPort = par("outputPort").intValue();
    auto remotePort = par("destPort").intValue();
    auto inputAddress = L3AddressResolver().resolve(par("localAddress"));
    auto outputAddress = L3AddressResolver().resolve(par("outputAddress"));
    destination = L3AddressResolver().resolve(par("destAddress"));
    if (inputAddress.getType() != L3Address::IPv4 || inputAddress.isUnspecified() ||
        outputAddress.getType() != L3Address::IPv4 || outputAddress.isUnspecified() ||
        destination.getType() != L3Address::IPv4 || destination.isUnspecified() ||
        inputPort <= 0 || inputPort > 65535 || outputPort <= 0 || outputPort > 65535 ||
        remotePort <= 0 || remotePort > 65535 ||
        (inputAddress == outputAddress && inputPort == outputPort))
        throw cRuntimeError("Invalid observation gateway IPv4 socket bindings");
    destinationPort = remotePort;
    inputSocket.setOutputGate(gate("socketOut"));
    outputSocket.setOutputGate(gate("socketOut"));
    inputSocket.setCallback(this);
    outputSocket.setCallback(this);
    inputSocket.bind(inputAddress, inputPort);
    outputSocket.bind(outputAddress, outputPort);
    submissionsUntilOldestFirst = udpOldestFirstInterval;
    accepting = true;
}

void MarineObservationGateway::handleStopOperation(LifecycleOperation *)
{
    stopAdmission();
    waitingForInputClose = true;
    waitingForOutputClose = true;
    inputSocket.close();
    outputSocket.close();
    delayActiveOperationFinish(par("stopOperationTimeout"));
}

void MarineObservationGateway::handleCrashOperation(LifecycleOperation *operation)
{
    stopAdmission();
    waitingForInputClose = false;
    waitingForOutputClose = false;
    if (operation->getRootModule() != getContainingNode(this)) {
        inputSocket.destroy();
        outputSocket.destroy();
    }
}

void MarineObservationGateway::stopAdmission()
{
    accepting = false;
    cancelEvent(serviceTimer);
    expireDueRecords();
    auto discarded = queue.size();
    queue.clear();
    queuedBytes = 0;
    recordEvent(DISCARDED_ON_STOP, discarded);
    emit(queueLengthSignal, 0L);
}

void MarineObservationGateway::socketClosed(UdpSocket *socket)
{
    if (socket == &inputSocket)
        waitingForInputClose = false;
    else
        waitingForOutputClose = false;
    if (operationalState == State::STOPPING_OPERATION && canFinishStop())
        finishActiveOperation();
}

bool MarineObservationGateway::canFinishStop() const
{
    return !waitingForInputClose && !waitingForOutputClose;
}

void MarineObservationGateway::socketErrorArrived(UdpSocket *, Indication *indication)
{
    socketErrors++;
    delete indication;
}

void MarineObservationGateway::recordEvent(Event event, int64_t count)
{
    if (count != 0) {
        counters[event] += count;
        emit(eventSignals[event], static_cast<intval_t>(count));
    }
}

void MarineObservationGateway::expireDueRecords()
{
    int64_t expired = 0;
    for (auto it = queue.begin(); it != queue.end();) {
        if (it->deadline && *it->deadline <= simTime()) {
            queuedBytes -= it->data->getChunkLength().get<B>();
            it = queue.erase(it);
            expired++;
        }
        else
            ++it;
    }
    if (expired != 0) {
        recordEvent(EXPIRED_IN_QUEUE, expired);
        emit(queueLengthSignal, static_cast<intval_t>(queue.size()));
    }
}

std::optional<simtime_t> MarineObservationGateway::getNextServiceTime() const
{
    return marineobservation::getNextServiceTime(nextEligible, simTime(), availability);
}

bool MarineObservationGateway::fitsUdpEgress(int bytes) const
{
    constexpr int ipv4UdpHeaderBytes = 20 + 8;
    return egressIpv4Mtu == 0 || bytes <= egressIpv4Mtu - ipv4UdpHeaderBytes;
}

bool MarineObservationGateway::fitsAnyEgress(int bytes) const
{
    return fitsUdpEgress(bytes);
}

void MarineObservationGateway::rescheduleService()
{
    cancelEvent(serviceTimer);
    if (!accepting || queue.empty())
        return;
    auto next = getNextServiceTime();
    for (const auto& record : queue) {
        if (record.deadline && (!next || *record.deadline < *next))
            next = record.deadline;
    }
    if (next)
        scheduleAt(*next, serviceTimer);
}

size_t MarineObservationGateway::selectQueuedRecord() const
{
    ASSERT(!queue.empty());
    if (submissionsUntilOldestFirst <= 1)
        return 0;
    auto earliest = std::min_element(queue.begin(), queue.end(),
        [](const QueuedRecord& first, const QueuedRecord& second) {
            if (!first.deadline)
                return false;
            return !second.deadline || *first.deadline < *second.deadline;
        });
    return std::distance(queue.begin(), earliest);
}

MarineObservationGateway::QueuedRecord MarineObservationGateway::takeQueuedRecord(size_t index)
{
    ASSERT(index < queue.size());
    auto it = queue.begin() + index;
    auto record = std::move(*it);
    queue.erase(it);
    queuedBytes -= record.data->getChunkLength().get<B>();
    return record;
}

void MarineObservationGateway::chargeSubmission()
{
    auto now = simTime();
    nextEligible = serviceInterval > SimTime::getMaxTime() - now ? std::nullopt : std::optional(now + serviceInterval);
    submissionsAttempted++;
}

MarineObservationGateway::QueuedRecord MarineObservationGateway::takeHeadForSubmission()
{
    auto record = takeQueuedRecord(0);
    chargeSubmission();
    return record;
}

void MarineObservationGateway::emitQueueLength()
{
    emit(queueLengthSignal, static_cast<intval_t>(queue.size()));
}

void MarineObservationGateway::emitQueueWait(const QueuedRecord& record)
{
    emit(queueWaitSignal, simTime() - record.enqueuedAt);
}

void MarineObservationGateway::submitHead()
{
    if (submissionsUntilOldestFirst > 1) {
        const auto earliest = std::min_element(queue.begin(), queue.end(),
            [](const QueuedRecord& first, const QueuedRecord& second) { return first.deadline < second.deadline; });
        std::rotate(queue.begin(), earliest, std::next(earliest));
    }
    auto record = takeHeadForSubmission();
    submitUdpRecord(std::move(record));
}

void MarineObservationGateway::submitUdpRecord(QueuedRecord record)
{
    if (!outputSocket.isOpen() || !gate("socketOut")->isPathOK())
        recordEvent(LOCAL_DROP);
    else {
        auto packet = new Packet("observation", record.data);
        packet->addTag<FragmentationReq>()->setDontFragment(true);
        // The socket takes ownership and the connection may discard the packet.
        std::unique_ptr<Packet> observation(hasListeners(packetSentSignal) ? packet->dup() : nullptr);
        outputSocket.sendTo(packet, destination, destinationPort);
        if (udpOldestFirstInterval != 0 && --submissionsUntilOldestFirst == 0)
            submissionsUntilOldestFirst = udpOldestFirstInterval;
        recordEvent(SUBMITTED);
        if (observation)
            emit(packetSentSignal, observation.get());
        emitQueueWait(record);
    }
    emitQueueLength();
}

void MarineObservationGateway::handleMessageWhenUp(cMessage *message)
{
    if (message == serviceTimer) {
        expireDueRecords();
        if (accepting && !queue.empty() && getNextServiceTime() == simTime())
            submitHead();
        rescheduleService();
    }
    else if (inputSocket.belongsToSocket(message))
        inputSocket.processMessage(message);
    else if (outputSocket.belongsToSocket(message))
        outputSocket.processMessage(message);
    else
        throw cRuntimeError("Unexpected observation gateway socket indication");
}

void MarineObservationGateway::socketDataArrived(UdpSocket *socket, Packet *packet)
{
    std::unique_ptr<Packet> owned(packet);
    if (!accepting)
        recordEvent(DISCARDED_AFTER_STOP);
    else {
        simtime_t creationTime;
        auto now = simTime();
        auto header = socket == &inputSocket ? MarineObservationCodec::readHeader(*packet, maxPayloadBytes, now, creationTime) : nullptr;
        Ptr<const BytesChunk> data;
        if (header != nullptr) {
            try {
                data = packet->peekDataAsBytes();
            }
            catch (const cRuntimeError&) {
                // The data could not be represented as an observation wire record.
            }
        }
        bool expiryEnabled = maxRecordAge > SIMTIME_ZERO;
        if (data == nullptr || (expiryEnabled && maxRecordAge > SimTime::getMaxTime() - creationTime))
            recordEvent(MALFORMED);
        else if (expiryEnabled && now - creationTime >= maxRecordAge)
            recordEvent(EXPIRED_ON_ARRIVAL);
        else {
            expireDueRecords();
            auto bytes = packet->getDataLength().get<B>();
            if (!fitsAnyEgress(bytes)) {
                admissionRefused++;
                emit(admissionRefusedSignal, 1L);
            }
            else if (queue.size() >= static_cast<uint64_t>(queueCapacity) || bytes > queueByteCapacity - queuedBytes)
                recordEvent(OVERFLOW);
            else {
                queue.push_back({data, now, expiryEnabled ? std::optional(creationTime + maxRecordAge) : std::nullopt});
                queuedBytes += bytes;
                recordEvent(ACCEPTED);
                emit(packetReceivedSignal, packet);
                emit(queueLengthSignal, static_cast<intval_t>(queue.size()));
            }
            rescheduleService();
        }
    }
    emit(ingressSignal, 1L);
}

void MarineObservationGateway::finish()
{
    ApplicationBase::finish();
    for (int i = 0; i < NUM_EVENTS; i++)
        recordScalar(eventNames[i], counters[i]);
    recordScalar("ingress", counters[ACCEPTED] + counters[MALFORMED] + counters[OVERFLOW] +
        counters[EXPIRED_ON_ARRIVAL] + counters[DISCARDED_AFTER_STOP] + admissionRefused);
    if (egressIpv4Mtu != 0)
        recordScalar("admissionRefused", admissionRefused);
    recordScalar("queued", queue.size());
    recordScalar("queuedBytes", queuedBytes);
    recordScalar("submissionsAttempted", submissionsAttempted);
    recordScalar("socketErrors", socketErrors);
    ASSERT(counters[ACCEPTED] == static_cast<int64_t>(queue.size()) + counters[SUBMITTED] +
        counters[EXPIRED_IN_QUEUE] + counters[LOCAL_DROP] + counters[DISCARDED_ON_STOP] +
        getAdditionalAccountedRecords());
}

} // namespace inet
