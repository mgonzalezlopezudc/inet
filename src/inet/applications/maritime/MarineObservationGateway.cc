// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/maritime/MarineObservationGateway.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <limits>
#include <sstream>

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

static simtime_t readDuration(const cPar& parameter)
{
    auto seconds = parameter.doubleValue();
    if (!std::isfinite(seconds))
        throw cRuntimeError("Nonfinite %s", parameter.getName());
    auto duration = SimTime(seconds);
    auto tickSeconds = static_cast<double>(duration.raw()) / SimTime::getScale();
    // NED unit conversion can introduce one double rounding step.
    if (seconds != tickSeconds && std::nextafter(seconds, tickSeconds) != tickSeconds)
        throw cRuntimeError("%s is not representable at the simulation time resolution", parameter.getName());
    return duration;
}

// Parse decimal configuration times as ticks without rounding through double.
static simtime_t parseAvailabilityTime(const std::string& token)
{
    auto invalid = [&]() {
        return cRuntimeError("Invalid or unrepresentable availability time '%s'", token.c_str());
    };
    auto unitPosition = token.find_first_not_of("0123456789.");
    auto unit = unitPosition == std::string::npos ? std::string() : token.substr(unitPosition);
    auto digits = token.substr(0, unitPosition);
    int scale = 0;
    if (!unit.empty() && unit != "s") {
        static const char *const units[] = {"ms", "us", "ns", "ps", "fs", "as"};
        auto it = std::find(std::begin(units), std::end(units), unit);
        if (it == std::end(units))
            throw invalid();
        scale = -3 * (it - std::begin(units) + 1);
    }
    auto dot = digits.find('.');
    if (digits.empty() || dot == 0 || (dot != std::string::npos &&
        (dot + 1 == digits.size() || digits.find('.', dot + 1) != std::string::npos)))
        throw invalid();
    int exponent = scale - SimTime::getScaleExp();
    if (dot != std::string::npos) {
        exponent -= static_cast<int>(digits.size() - dot - 1);
        digits.erase(dot, 1);
    }
    while (!digits.empty() && digits.back() == '0') {
        digits.pop_back();
        exponent++;
    }
    if (digits.empty())
        return SIMTIME_ZERO;
    int64_t value;
    auto result = std::from_chars(digits.data(), digits.data() + digits.size(), value);
    if (result.ec != std::errc() || exponent < 0)
        throw invalid();
    for (int i = 0; i < exponent; i++) {
        if (value > std::numeric_limits<int64_t>::max() / 10)
            throw invalid();
        value *= 10;
    }
    return SimTime::fromRaw(value);
}

MarineObservationGateway::~MarineObservationGateway()
{
    cancelAndDelete(serviceTimer);
}

void MarineObservationGateway::readAvailability()
{
    std::istringstream input(par("availability").stringValue());
    std::string startText, endText;
    while (input >> startText) {
        if (!(input >> endText))
            throw cRuntimeError("Each availability interval must have a start and an end");
        auto start = parseAvailabilityTime(startText);
        auto end = parseAvailabilityTime(endText);
        if (start >= end || (!availability.empty() && start < availability.back().end))
            throw cRuntimeError("Availability intervals must be sorted, disjoint and nonempty");
        if (!availability.empty() && start == availability.back().end)
            availability.back().end = end;
        else
            availability.push_back({start, end});
    }
}

void MarineObservationGateway::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        auto payloadLimit = par("maxPayloadBytes").intValue();
        if (payloadLimit < 0 || payloadLimit > MarineObservationCodec::MAX_IPV4_PAYLOAD_BYTES)
            throw cRuntimeError("Invalid maxPayloadBytes");
        maxPayloadBytes = payloadLimit;
        queueCapacity = par("queueCapacity").intValue();
        queueByteCapacity = par("queueByteCapacity").intValue();
        serviceInterval = readDuration(par("serviceInterval"));
        maxRecordAge = readDuration(par("maxRecordAge"));
        if (queueCapacity <= 0 || queueByteCapacity <= 0 || serviceInterval <= SIMTIME_ZERO ||
            (maxRecordAge != SimTime(-1) && maxRecordAge <= SIMTIME_ZERO))
            throw cRuntimeError("Invalid observation queue, service interval or record age");
        readAvailability();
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
    if (operationalState == State::STOPPING_OPERATION && !waitingForInputClose && !waitingForOutputClose)
        finishActiveOperation();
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
    if (!nextEligible)
        return std::nullopt;
    auto earliest = std::max(simTime(), *nextEligible);
    if (availability.empty())
        return earliest;
    for (const auto& interval : availability) {
        if (earliest < interval.end)
            return std::max(earliest, interval.start);
    }
    return std::nullopt;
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

void MarineObservationGateway::submitHead()
{
    auto record = std::move(queue.front());
    queue.pop_front();
    queuedBytes -= record.data->getChunkLength().get<B>();
    auto now = simTime();
    nextEligible = serviceInterval > SimTime::getMaxTime() - now ? std::nullopt : std::optional(now + serviceInterval);
    submissionsAttempted++;

    if (!outputSocket.isOpen() || !gate("socketOut")->isPathOK())
        recordEvent(LOCAL_DROP);
    else {
        auto packet = new Packet("observation", record.data);
        packet->addTag<FragmentationReq>()->setDontFragment(true);
        // The socket takes ownership and the connection may discard the packet.
        std::unique_ptr<Packet> observation(hasListeners(packetSentSignal) ? packet->dup() : nullptr);
        outputSocket.sendTo(packet, destination, destinationPort);
        recordEvent(SUBMITTED);
        if (observation)
            emit(packetSentSignal, observation.get());
        emit(queueWaitSignal, now - record.enqueuedAt);
    }
    emit(queueLengthSignal, static_cast<intval_t>(queue.size()));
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
            if (queue.size() >= static_cast<uint64_t>(queueCapacity) || bytes > queueByteCapacity - queuedBytes)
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
        counters[EXPIRED_ON_ARRIVAL] + counters[DISCARDED_AFTER_STOP]);
    recordScalar("queued", queue.size());
    recordScalar("queuedBytes", queuedBytes);
    recordScalar("submissionsAttempted", submissionsAttempted);
    recordScalar("socketErrors", socketErrors);
    ASSERT(counters[ACCEPTED] == static_cast<int64_t>(queue.size()) + counters[SUBMITTED] +
        counters[EXPIRED_IN_QUEUE] + counters[LOCAL_DROP] + counters[DISCARDED_ON_STOP]);
}

} // namespace inet
