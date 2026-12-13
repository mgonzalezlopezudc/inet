// SPDX-License-Identifier: LGPL-3.0-or-later

#include <deque>

#include "inet/applications/maritimevde/MarineVdeTerProfile.h"
#include "inet/applications/maritime/MarineObservationTiming.h"
#include "inet/common/InitStages.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/vdes/ter/VdeSocket.h"

namespace inet {

using namespace vdes::ter;

/**
 * @ingroup maritime_observations
 *
 * Queues observations for the stationary ship's terrestrial VDE service and tracks requests through
 * completion.
 */
class MarineVdeTerGateway : public cSimpleModule, public VdeSocket::Callback
{
  private:
    struct QueuedRecord {
        Ptr<const BytesChunk> bytes;
        std::optional<simtime_t> deadline;
    };

    VdeSocket socket;
    cMessage *serviceTimer = nullptr;
    uint32_t destination = 0;
    std::deque<QueuedRecord> queue;
    std::optional<uint64_t> outstanding;
    int64_t queuedBytes = 0;
    int64_t queueCapacity = 0;
    int64_t queueByteCapacity = 0;
    simtime_t serviceInterval;
    simtime_t maxRecordAge;
    std::optional<simtime_t> nextEligible = SIMTIME_ZERO;
    std::vector<marineobservation::AvailabilityInterval> availability;
    int64_t ingress = 0;
    int64_t malformed = 0;
    int64_t expiredOnArrival = 0;
    int64_t overflow = 0;
    int64_t accepted = 0;
    int64_t expiredInQueue = 0;
    int64_t localDrop = 0;
    int64_t submitted = 0;
    int64_t completedSuccess = 0;
    int64_t completedFailure = 0;

    void count(simsignal_t event, int64_t& total, int64_t delta = 1);
    void expireDueRecords();
    void admit(Packet *packet);
    std::optional<simtime_t> getNextServiceTime() const;
    void rescheduleService();
    void submitHead();

  protected:
    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *message) override;
    virtual void finish() override;
    virtual void socketBound(VdeServiceResult result) override;
    virtual void socketClosed() override {}
    virtual void shortDataReceived(const VdeTerShortData&) override {}
    virtual void sendCompleted(uint64_t requestId, VdeServiceResult result) override;

  public:
    virtual ~MarineVdeTerGateway() { cancelAndDelete(serviceTimer); }
};

Define_Module(MarineVdeTerGateway);

static const simsignal_t ingressSignal = cComponent::registerSignal("ingress");
static const simsignal_t malformedSignal = cComponent::registerSignal("malformed");
static const simsignal_t expiredOnArrivalSignal = cComponent::registerSignal("expiredOnArrival");
static const simsignal_t overflowSignal = cComponent::registerSignal("overflow");
static const simsignal_t acceptedSignal = cComponent::registerSignal("accepted");
static const simsignal_t expiredInQueueSignal = cComponent::registerSignal("expiredInQueue");
static const simsignal_t localDropSignal = cComponent::registerSignal("localDrop");
static const simsignal_t submittedSignal = cComponent::registerSignal("submitted");
static const simsignal_t completedSuccessSignal = cComponent::registerSignal("completedSuccess");
static const simsignal_t completedFailureSignal = cComponent::registerSignal("completedFailure");
static const simsignal_t completionResultSignal = cComponent::registerSignal("completionResult");
static const simsignal_t queueLengthSignal = cComponent::registerSignal("queueLength");
static const simsignal_t outstandingSignal = cComponent::registerSignal("outstanding");

void MarineVdeTerGateway::initialize(int stage)
{
    if (stage == INITSTAGE_LOCAL) {
        destination = maritimevde::readStationId(par("shoreStationId"));
        queueCapacity = par("queueCapacity");
        queueByteCapacity = par("queueByteCapacity");
        serviceInterval = marineobservation::readDuration(par("serviceInterval"));
        maxRecordAge = marineobservation::readDuration(par("maxRecordAge"));
        if (queueCapacity <= 0 || queueByteCapacity <= 0 || serviceInterval <= SIMTIME_ZERO ||
            (maxRecordAge != SimTime(-1) && maxRecordAge <= SIMTIME_ZERO))
            throw cRuntimeError("Invalid TER observation queue, service interval or record age");
        availability = marineobservation::readAvailability(par("availability"));
        serviceTimer = new cMessage("TER observation service");
        serviceTimer->setSchedulingPriority(1);
    }
    else if (stage == INITSTAGE_APPLICATION_LAYER) {
        socket.setOutputGate(gate("socketOut"));
        socket.setCallback(this);
        socket.bind();
    }
}

void MarineVdeTerGateway::count(simsignal_t event, int64_t& total, int64_t delta)
{
    total += delta;
    emit(event, static_cast<intval_t>(delta));
}

void MarineVdeTerGateway::admit(Packet *packet)
{
    std::unique_ptr<Packet> owned(packet);
    count(ingressSignal, ingress);
    expireDueRecords();

    simtime_t creationTime;
    auto now = simTime();
    auto header = MarineObservationCodec::readHeader(*packet, maritimevde::MAX_TER_PAYLOAD_BYTES, now, creationTime);
    Ptr<const BytesChunk> data;
    if (header != nullptr) {
        try {
            data = packet->peekDataAsBytes();
        }
        catch (const cRuntimeError&) {
            // The input cannot be represented as observation wire bytes.
        }
    }

    auto expiryEnabled = maxRecordAge > SIMTIME_ZERO;
    if (data == nullptr || (expiryEnabled && maxRecordAge > SimTime::getMaxTime() - creationTime))
        count(malformedSignal, malformed);
    else if (expiryEnabled && now - creationTime >= maxRecordAge)
        count(expiredOnArrivalSignal, expiredOnArrival);
    else {
        auto bytes = data->getChunkLength().get<B>();
        if (queue.size() >= static_cast<uint64_t>(queueCapacity) || bytes > queueByteCapacity - queuedBytes)
            count(overflowSignal, overflow);
        else {
            queue.push_back({data, expiryEnabled ? std::optional(creationTime + maxRecordAge) : std::nullopt});
            queuedBytes += bytes;
            count(acceptedSignal, accepted);
            emit(packetReceivedSignal, packet);
            emit(queueLengthSignal, static_cast<intval_t>(queue.size()));
        }
    }
    rescheduleService();
}

void MarineVdeTerGateway::expireDueRecords()
{
    int64_t expired = 0;
    for (auto it = queue.begin(); it != queue.end();) {
        if (it->deadline && *it->deadline <= simTime()) {
            queuedBytes -= it->bytes->getChunkLength().get<B>();
            it = queue.erase(it);
            expired++;
        }
        else
            ++it;
    }
    if (expired != 0) {
        count(expiredInQueueSignal, expiredInQueue, expired);
        emit(queueLengthSignal, static_cast<intval_t>(queue.size()));
    }
}

std::optional<simtime_t> MarineVdeTerGateway::getNextServiceTime() const
{
    if (!socket.isOpen() || outstanding)
        return std::nullopt;
    return marineobservation::getNextServiceTime(nextEligible, simTime(), availability);
}

void MarineVdeTerGateway::rescheduleService()
{
    cancelEvent(serviceTimer);
    if (queue.empty())
        return;
    auto next = getNextServiceTime();
    for (const auto& record : queue) {
        if (record.deadline && (!next || *record.deadline < *next))
            next = record.deadline;
    }
    if (next)
        scheduleAt(*next, serviceTimer);
}

void MarineVdeTerGateway::submitHead()
{
    auto record = std::move(queue.front());
    queue.pop_front();
    queuedBytes -= record.bytes->getChunkLength().get<B>();
    auto now = simTime();
    nextEligible = serviceInterval > SimTime::getMaxTime() - now ? std::nullopt : std::optional(now + serviceInterval);
    if (!gate("socketOut")->isPathOK())
        count(localDropSignal, localDrop);
    else {
        outstanding = socket.sendShortData(destination, record.bytes->getBytes(), VDE_SHORT_ACKNOWLEDGED,
            record.deadline.value_or(SIMTIME_ZERO));
        count(submittedSignal, submitted);
        emit(outstandingSignal, 1L);
        if (hasListeners(packetSentSignal)) {
            Packet observation("observation", record.bytes);
            emit(packetSentSignal, &observation);
        }
    }
    emit(queueLengthSignal, static_cast<intval_t>(queue.size()));
}

void MarineVdeTerGateway::handleMessage(cMessage *message)
{
    if (message == serviceTimer) {
        expireDueRecords();
        if (!queue.empty() && getNextServiceTime() == simTime())
            submitHead();
        rescheduleService();
    }
    else if (message->arrivedOn("localIn"))
        admit(check_and_cast<Packet *>(message));
    else
        socket.processMessage(message);
}

void MarineVdeTerGateway::socketBound(VdeServiceResult result)
{
    if (result != VDE_SUCCESS)
        throw cRuntimeError("TER gateway binding failed with result %d", result);
    rescheduleService();
}

void MarineVdeTerGateway::sendCompleted(uint64_t requestId, VdeServiceResult result)
{
    if (outstanding != requestId)
        throw cRuntimeError("Unexpected TER gateway completion for request %" PRIu64, requestId);
    outstanding.reset();
    if (result == VDE_SUCCESS)
        count(completedSuccessSignal, completedSuccess);
    else
        count(completedFailureSignal, completedFailure);
    emit(completionResultSignal, static_cast<intval_t>(result));
    emit(outstandingSignal, 0L);
    rescheduleService();
}

void MarineVdeTerGateway::finish()
{
    recordScalar("ingress", ingress);
    recordScalar("malformed", malformed);
    recordScalar("expiredOnArrival", expiredOnArrival);
    recordScalar("overflow", overflow);
    recordScalar("accepted", accepted);
    recordScalar("queued", queue.size());
    recordScalar("queuedBytes", queuedBytes);
    recordScalar("expiredInQueue", expiredInQueue);
    recordScalar("discardedOnStop", 0);
    recordScalar("localDrop", localDrop);
    recordScalar("submitted", submitted);
    recordScalar("outstanding", outstanding.has_value());
    recordScalar("completedSuccess", completedSuccess);
    recordScalar("completedFailure", completedFailure);
    ASSERT(ingress == malformed + expiredOnArrival + overflow + accepted);
    ASSERT(accepted == static_cast<int64_t>(queue.size()) + expiredInQueue + localDrop + submitted);
    ASSERT(submitted == outstanding.has_value() + completedSuccess + completedFailure);
}

} // namespace inet
