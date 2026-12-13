// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>

#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/applications/maritime/MarineObservationSink.h"
#include "inet/applications/maritime/MarineObservationTiming.h"
#include "inet/common/Simsignals.h"
#include "inet/linklayer/vdes/sat/VdeSatFrameCodec.h"
#include "inet/linklayer/vdes/ter/VdeSocket.h"
#include "inet/linklayer/vdes/ter/VdeTerDataFragment_m.h"
#include "inet/linklayer/vdes/ter/VdeTerUnsignedSegment.h"

namespace inet {

using namespace vdes::ter;

namespace {

uint32_t readAddress(const cPar& parameter)
{
    auto value = parameter.intValue();
    if (value <= 0 || value > UINT32_MAX)
        throw cRuntimeError("Invalid SAT address in %s", parameter.getName());
    return value;
}

simtime_t readMaximumAge(const cPar& parameter)
{
    auto age = marineobservation::readDuration(parameter);
    if (age <= SIMTIME_ZERO)
        throw cRuntimeError("%s must be positive", parameter.getName());
    return age;
}

int readMaxSatPayload(const cPar& parameter)
{
    constexpr auto maximum = std::min(MarineObservationCodec::MAX_IPV4_PAYLOAD_BYTES,
        VdeTerUnsignedSegment::MAX_PAYLOAD_BYTES - MarineObservationCodec::HEADER_BYTES);
    auto limit = parameter.intValue();
    if (limit < 0 || limit > maximum)
        throw cRuntimeError("Invalid SAT observation payload limit");
    return limit;
}

Ptr<const MarineObservationHeader> readDatedObservation(const Packet& packet, int limit, simtime_t age, simtime_t& deadline)
{
    simtime_t created;
    auto header = MarineObservationCodec::readHeader(packet, limit, simTime(), created);
    if (!header || age > SimTime::getMaxTime() - created)
        return nullptr;
    deadline = created + age;
    return header;
}

} // namespace

/**
 * @ingroup maritime_observations
 *
 * Manages the asynchronous VDE socket lifecycle shared by satellite observation senders and
 * receivers.
 */
class MarineVdeSatEndpoint : public ApplicationBase, public VdeSocket::Callback
{
  protected:
    enum class Binding { CLOSED, BINDING, BOUND, CLOSING };
    std::unique_ptr<VdeSocket> socket;
    Binding binding = Binding::CLOSED;
    bool restartBlocked = false;
    simtime_t stopTimeout;
    simtime_t maximumAge;
    uint32_t destination = 0;
    int payloadLimit = 0;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override
    {
        if (stage == INITSTAGE_LOCAL) {
            maximumAge = readMaximumAge(par("maximumAge"));
            payloadLimit = readMaxSatPayload(par("maxPayloadBytes"));
            destination = readAddress(par("destinationId"));
            stopTimeout = readMaximumAge(par("stopOperationTimeout"));
        }
        ApplicationBase::initialize(stage);
    }

    virtual void handleStartOperation(LifecycleOperation *) override
    {
        if (restartBlocked || binding != Binding::CLOSED)
            throw cRuntimeError("Cannot restart the SAT endpoint without confirmation that its previous binding closed");
        socket = std::make_unique<VdeSocket>();
        binding = Binding::BINDING;
        socket->setServiceProtocol(vdes::sat::vdeSatProtocol);
        socket->setOutputGate(gate("socketOut"));
        socket->setCallback(this);
        socket->bind();
    }

    void closeWhenBound()
    {
        if (binding == Binding::BOUND) {
            binding = Binding::CLOSING;
            socket->close();
        }
    }

    virtual void handleStopOperation(LifecycleOperation *) override
    {
        if (binding != Binding::CLOSED) {
            delayActiveOperationFinish(stopTimeout);
            closeWhenBound();
        }
    }

    virtual void handleCrashOperation(LifecycleOperation *) override
    {
        restartBlocked = restartBlocked || binding != Binding::CLOSED;
        if (socket)
            socket->destroy();
        binding = Binding::CLOSED;
    }

    virtual void handleMessageWhenUp(cMessage *message) override
    {
        if (!socket || !socket->belongsToSocket(message) || binding == Binding::CLOSED)
            delete message;
        else {
            const auto indication = dynamic_cast<const VdeServiceIndication *>(message);
            if (binding == Binding::CLOSING && indication && indication->getOperation() == VDE_CLOSE &&
                indication->getResult() != VDE_SUCCESS)
                throw cRuntimeError("SAT endpoint close was not confirmed");
            socket->processMessage(message);
        }
    }

    virtual void handleMessageWhenDown(cMessage *message) override { delete message; }

    virtual void socketBound(VdeServiceResult result) override
    {
        if (result != VDE_SUCCESS)
            throw cRuntimeError("SAT observation endpoint failed to bind with result %d", result);
        binding = Binding::BOUND;
        if (operationalState == State::STOPPING_OPERATION)
            closeWhenBound();
    }

    virtual void socketClosed() override
    {
        binding = Binding::CLOSED;
        if (operationalState == State::STOPPING_OPERATION)
            finishActiveOperation();
    }
    virtual void sendCompleted(uint64_t, VdeServiceResult) override {}
    virtual void shortDataReceived(const VdeTerShortData&) override {}
};

/**
 * @ingroup maritime_observations
 *
 * Requests an allocated satellite uplink for each admitted observation identity.
 */
class MarineVdeSatSender : public MarineVdeSatEndpoint
{
    using Identity = std::pair<uint32_t, uint64_t>;
    std::map<Identity, simtime_t> submittedIdentities;
    std::optional<uint64_t> outstanding;
    size_t maxTracked = 0;
    int64_t submitted = 0;
    int64_t refused = 0;
    int64_t duplicate = 0;
    int64_t completedSuccess = 0;
    int64_t completedFailure = 0;
    int64_t aborted = 0;
    std::map<VdeServiceResult, int64_t> completionResults;

    virtual void initialize(int stage) override
    {
        MarineVdeSatEndpoint::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            auto limit = par("maxTrackedRecords").intValue();
            if (limit <= 0)
                throw cRuntimeError("maxTrackedRecords must be positive");
            maxTracked = limit;
        }
    }

    virtual void handleMessageWhenUp(cMessage *message) override
    {
        if (!message->arrivedOn("localIn")) {
            MarineVdeSatEndpoint::handleMessageWhenUp(message);
            return;
        }
        const std::unique_ptr<Packet> packet(check_and_cast<Packet *>(message));
        simtime_t deadline;
        const auto header = readDatedObservation(*packet, payloadLimit, maximumAge, deadline);
        if (!header || deadline <= simTime()) {
            refused++;
            return;
        }
        for (auto it = submittedIdentities.begin(); it != submittedIdentities.end();) {
            if (it->second <= simTime())
                it = submittedIdentities.erase(it);
            else
                ++it;
        }
        const Identity identity{header->getSourceId(), header->getSequence()};
        if (submittedIdentities.count(identity)) {
            duplicate++;
            return;
        }
        if (outstanding || submittedIdentities.size() >= maxTracked || binding != Binding::BOUND ||
            operationalState != State::OPERATING)
        {
            refused++;
            return;
        }
        Ptr<const BytesChunk> bytes;
        try {
            bytes = packet->peekDataAsBytes();
        }
        catch (const cRuntimeError&) {
            refused++;
            return;
        }
        outstanding = socket->sendSegment(destination, bytes->getBytes(), deadline);
        submittedIdentities.emplace(identity, deadline);
        submitted++;
        emit(packetSentSignal, packet.get());
    }

    virtual void sendCompleted(uint64_t request, VdeServiceResult result) override
    {
        if (outstanding != request)
            throw cRuntimeError("Unexpected SAT observation completion");
        outstanding.reset();
        completionResults[result]++;
        if (result == VDE_SUCCESS)
            completedSuccess++;
        else
            completedFailure++;
    }

    virtual void socketClosed() override
    {
        if (outstanding)
            throw cRuntimeError("SAT socket closed before reporting its outstanding observation");
        MarineVdeSatEndpoint::socketClosed();
    }

    virtual void handleCrashOperation(LifecycleOperation *operation) override
    {
        if (outstanding) {
            outstanding.reset();
            aborted++;
        }
        MarineVdeSatEndpoint::handleCrashOperation(operation);
    }

    virtual void finish() override
    {
        recordScalar("submitted", submitted);
        recordScalar("refused", refused);
        recordScalar("duplicate", duplicate);
        recordScalar("completedSuccess", completedSuccess);
        recordScalar("completedFailure", completedFailure);
        recordScalar("aborted", aborted);
        recordScalar("outstanding", outstanding.has_value());
        for (const auto& [result, count] : completionResults)
            recordScalar(("completionResult-" + std::to_string(result)).c_str(), count);
    }
};

/**
 * @ingroup maritime_observations
 *
 * Validates an incoming satellite segment before passing the observation to the modeled ground
 * feed.
 */
class MarineVdeSatReceiver : public MarineVdeSatEndpoint
{
    uint32_t vessel = 0;
    int64_t received = 0;
    int64_t handedOff = 0;
    int64_t refused = 0;

    virtual void initialize(int stage) override
    {
        MarineVdeSatEndpoint::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            vessel = readAddress(par("vesselId"));
            if (!gate("groundOut")->isPathOK())
                throw cRuntimeError("Connect the SAT receiver to a modeled ground path");
        }
    }

    virtual void segmentReceived(const VdeTerSegmentData& data) override
    {
        received++;
        if (data.getSourceId() != vessel || data.getDestinationId() != destination ||
            data.getPayloadArraySize() > static_cast<size_t>(MarineObservationCodec::HEADER_BYTES + payloadLimit))
        {
            refused++;
            return;
        }
        std::vector<uint8_t> bytes(data.getPayloadArraySize());
        for (size_t i = 0; i < bytes.size(); i++)
            bytes[i] = data.getPayload(i);
        auto packet = std::make_unique<Packet>("SAT observation", makeShared<BytesChunk>(std::move(bytes)));
        simtime_t deadline;
        if (!readDatedObservation(*packet, payloadLimit, maximumAge, deadline) || simTime() >= deadline) {
            refused++;
            return;
        }
        handedOff++;
        emit(packetReceivedSignal, packet.get());
        send(packet.release(), "groundOut");
    }

    virtual void finish() override
    {
        recordScalar("satReceipts", received);
        recordScalar("groundHandoffs", handedOff);
        recordScalar("refused", refused);
    }
};

/**
 * @ingroup maritime_observations
 *
 * Rechecks the original observation deadline at the final UDP destination so ground transit counts
 * toward end-to-end delay.
 */
class MarineDeadlineObservationSink : public MarineObservationSink
{
    simtime_t maximumAge;
    int64_t expiredAtShore = 0;

    virtual void initialize(int stage) override
    {
        MarineObservationSink::initialize(stage);
        if (stage == INITSTAGE_LOCAL)
            maximumAge = readMaximumAge(par("maximumAge"));
    }

    virtual void socketDataArrived(UdpSocket *socket, Packet *raw) override
    {
        std::unique_ptr<Packet> packet(raw);
        simtime_t created;
        if (accepting && MarineObservationCodec::readHeader(*packet, maxPayloadBytes, simTime(), created) &&
            simTime() - created >= maximumAge)
            expiredAtShore++;
        else
            MarineObservationSink::socketDataArrived(socket, packet.release());
    }

    virtual void finish() override
    {
        MarineObservationSink::finish();
        recordScalar("expiredAtShore", expiredAtShore);
    }
};

Define_Module(MarineVdeSatSender);
Define_Module(MarineVdeSatReceiver);
Define_Module(MarineDeadlineObservationSink);

} // namespace inet
