// SPDX-License-Identifier: LGPL-3.0-or-later

#include <algorithm>
#include <map>

#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/applications/maritimevde/MarineMultiBearerGateway.h"
#include "inet/common/Simsignals.h"
#include "inet/linklayer/vdes/sat/VdeSatFrameCodec.h"
#include "inet/linklayer/vdes/ter/VdeTerUnsignedSegment.h"

namespace inet {

using namespace vdes::ter;

static const simsignal_t satSubmittedSignal = cComponent::registerSignal("satSubmitted");
static const simsignal_t satCompletionResultSignal = cComponent::registerSignal("satCompletionResult");

/**
 * @ingroup maritime_observations
 *
 * Adds allocated satellite VDE as a fallback or as a candidate for adaptive selection.
 */
class MarineSatMultiBearerGateway : public MarineMultiBearerGateway
{
    class SatCallbacks : public VdeSocket::Callback
    {
        MarineSatMultiBearerGateway& owner;

      public:
        explicit SatCallbacks(MarineSatMultiBearerGateway& owner) : owner(owner) {}
        virtual void socketBound(VdeServiceResult result) override { owner.satBound(result); }
        virtual void socketClosed() override { owner.satClosed(); }
        virtual void sendCompleted(uint64_t request, VdeServiceResult result) override { owner.satCompleted(request, result); }
        virtual void shortDataReceived(const VdeTerShortData&) override {}
    };

    enum class SatBinding { CLOSED, BINDING, BOUND, CLOSING };
    using Identity = std::pair<uint32_t, uint64_t>;
    SatCallbacks satCallbacks{*this};
    std::unique_ptr<VdeSocket> satSocket;
    SatBinding satBinding = SatBinding::CLOSED;
    bool satRestartBlocked = false;
    std::optional<uint64_t> satOutstanding;
    std::optional<Identity> satOutstandingTrace;
    std::vector<marineobservation::AvailabilityInterval> satAvailability;
    std::map<Identity, simtime_t> satHistory;
    uint32_t destinationId = 0;
    size_t satHistoryCapacity = 0;
    int satRecordLimit = 0;
    int64_t satSubmitted = 0;
    int64_t satSuccess = 0;
    int64_t satFailure = 0;
    int64_t satAborted = 0;
    int64_t satDuplicate = 0;
    int64_t satStaleIndication = 0;
    std::map<VdeServiceResult, int64_t> satResults;

    static Identity readIdentity(const QueuedRecord& record);
    bool isSatDuplicate(const QueuedRecord& record) const;
    std::optional<simtime_t> getNextSatTime(const QueuedRecord& record) const;
    ServiceDecision previewSatService() const;
    void submitExactSat(const ServiceDecision& decision);
    void closeSatWhenBound();
    void satBound(VdeServiceResult result);
    void satClosed();
    void satCompleted(uint64_t request, VdeServiceResult result);

  protected:
    virtual void initialize(int stage) override;
    virtual bool fitsAnyEgress(int bytes) const override;
    virtual std::optional<simtime_t> getNextServiceTime() const override;
    virtual void submitHead() override;
    virtual bool canFinishStop() const override;
    virtual int64_t getAdditionalAccountedRecords() const override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    virtual void handleMessageWhenUp(cMessage *message) override;
    virtual void handleMessageWhenDown(cMessage *message) override;
    virtual void finish() override;
};

Define_Module(MarineSatMultiBearerGateway);

void MarineSatMultiBearerGateway::initialize(int stage)
{
    MarineMultiBearerGateway::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        bearerEstimates.push_back(marineobservation::readBearerEstimate(this, "sat", marineobservation::BearerId::SAT, selectionConfig.adaptive));
        auto configuredDestination = par("satDestinationId").intValue();
        auto configuredLimit = par("maxSatRecordBytes").intValue();
        auto configuredHistory = par("satHistoryCapacity").intValue();
        satAvailability = marineobservation::readAvailability(par("satAvailability"));
        if (configuredDestination <= 0 || configuredDestination > UINT32_MAX ||
            configuredLimit < MarineObservationCodec::HEADER_BYTES ||
            configuredLimit > VdeTerUnsignedSegment::MAX_PAYLOAD_BYTES || configuredHistory <= 0 ||
            satAvailability.empty() || maxRecordAge <= SIMTIME_ZERO)
            throw cRuntimeError("SAT selection requires a destination, bounded record and history sizes, contact windows and a positive record age");
        destinationId = configuredDestination;
        satRecordLimit = configuredLimit;
        satHistoryCapacity = configuredHistory;
    }
}

MarineSatMultiBearerGateway::Identity MarineSatMultiBearerGateway::readIdentity(const QueuedRecord& record)
{
    const auto header = record.data->peek<MarineObservationHeader>(Chunk::ForwardIterator(B(0)), B(MarineObservationCodec::HEADER_BYTES));
    return {header->getSourceId(), header->getSequence()};
}

bool MarineSatMultiBearerGateway::isSatDuplicate(const QueuedRecord& record) const
{
    if (satHistory.empty())
        return false;
    const auto it = satHistory.find(readIdentity(record));
    return it != satHistory.end() && it->second > simTime();
}

bool MarineSatMultiBearerGateway::fitsAnyEgress(int bytes) const
{
    return bytes <= satRecordLimit || MarineMultiBearerGateway::fitsAnyEgress(bytes);
}

std::optional<simtime_t> MarineSatMultiBearerGateway::getNextSatTime(const QueuedRecord& record) const
{
    if (record.data->getChunkLength().get<B>() > satRecordLimit || satOutstanding ||
        satBinding != SatBinding::BOUND || !gate("satSocketOut")->isPathOK() || !record.deadline)
        return std::nullopt;
    auto ready = simTime();
    size_t live = 0;
    std::optional<simtime_t> earliest;
    for (const auto& entry : satHistory)
        if (entry.second > simTime()) {
            ++live;
            if (!earliest || entry.second < *earliest)
                earliest = entry.second;
        }
    if (live >= satHistoryCapacity)
        ready = std::max(ready, *earliest);
    const auto next = marineobservation::getNextServiceTime(nextEligible, ready, satAvailability);
    return next && *next < *record.deadline ? next : std::nullopt;
}

MarineMultiBearerGateway::ServiceDecision MarineSatMultiBearerGateway::previewSatService() const
{
    if (queue.empty())
        return {};
    auto index = selectQueuedRecord();
    const auto& record = queue[index];
    if (isSatDuplicate(record))
        return {index, ServiceDisposition::DROP_DUPLICATE, std::nullopt, simTime()};
    auto decision = previewExactService(getNextSatTime(record));
    ASSERT(decision.index == index);
    return decision;
}

std::optional<simtime_t> MarineSatMultiBearerGateway::getNextServiceTime() const
{
    if (exactRecordSelection)
        return previewSatService().next;
    if (isSatDuplicate(queue.front()))
        return simTime();
    const auto terrestrial = MarineMultiBearerGateway::getNextServiceTime();
    const auto satellite = getNextSatTime(queue.front());
    return !satellite ? terrestrial : !terrestrial ? satellite : std::min(*terrestrial, *satellite);
}

void MarineSatMultiBearerGateway::submitHead()
{
    if (exactRecordSelection) {
        auto decision = previewSatService();
        if (decision.disposition == ServiceDisposition::DROP_DUPLICATE) {
            takeQueuedRecord(*decision.index);
            satDuplicate++;
            recordEvent(LOCAL_DROP);
            emitQueueLength();
        }
        else if (decision.bearer == marineobservation::BearerId::SAT)
            submitExactSat(decision);
        else {
            ASSERT(decision.disposition == ServiceDisposition::SUBMIT);
            submitExactRecord(decision);
        }
        return;
    }
    if (isSatDuplicate(queue.front())) {
        queuedBytes -= queue.front().data->getChunkLength().get<B>();
        queue.pop_front();
        satDuplicate++;
        recordEvent(LOCAL_DROP);
        emitQueueLength();
        return;
    }
    if (MarineMultiBearerGateway::getNextServiceTime() == simTime()) {
        submitLegacyHead(getNextSatTime(queue.front()) == simTime() ? 4 : 0);
        return;
    }
    ASSERT(getNextSatTime(queue.front()) == simTime());
    auto readyMask = static_cast<uint8_t>(4 |
        (getNextUdpTime(queue.front().data->getChunkLength().get<B>()) == simTime() ? 1 : 0) |
        (getNextTerTime(queue.front().data->getChunkLength().get<B>()) == simTime() ? 2 : 0));
    for (auto it = satHistory.begin(); it != satHistory.end();) {
        if (it->second <= simTime())
            it = satHistory.erase(it);
        else
            ++it;
    }
    auto record = takeHeadForSubmission();
    const auto bytes = staticPtrCast<const BytesChunk>(record.data);
    satOutstanding = satSocket->sendSegment(destinationId, bytes->getBytes(), *record.deadline);
    satOutstandingTrace = readIdentity(record);
    satHistory.emplace(*satOutstandingTrace, *record.deadline);
    satSubmitted++;
    emitBearerHandoff(record, marineobservation::BearerId::SAT, satOutstanding, readyMask);
    emit(satSubmittedSignal, 1L);
    if (hasListeners(packetSentSignal)) {
        Packet observation("SAT observation", record.data);
        emit(packetSentSignal, &observation);
    }
    emitQueueWait(record);
    emitQueueLength();
}

void MarineSatMultiBearerGateway::submitExactSat(const ServiceDecision& decision)
{
    ASSERT(decision.index && decision.disposition == ServiceDisposition::SUBMIT &&
            decision.bearer == marineobservation::BearerId::SAT);
    for (auto it = satHistory.begin(); it != satHistory.end();) {
        if (it->second <= simTime())
            it = satHistory.erase(it);
        else
            ++it;
    }
    auto record = takeQueuedRecord(*decision.index);
    const auto bytes = staticPtrCast<const BytesChunk>(record.data);
    satOutstanding = satSocket->sendSegment(destinationId, bytes->getBytes(), *record.deadline);
    satOutstandingTrace = readIdentity(record);
    chargeSubmission();
    if (udpOldestFirstInterval != 0 && --submissionsUntilOldestFirst == 0)
        submissionsUntilOldestFirst = udpOldestFirstInterval;
    previousBearer = marineobservation::BearerId::SAT;
    satHistory.emplace(*satOutstandingTrace, *record.deadline);
    satSubmitted++;
    emitBearerHandoff(record, marineobservation::BearerId::SAT, satOutstanding, decision.readyMask);
    emit(satSubmittedSignal, 1L);
    if (hasListeners(packetSentSignal)) {
        Packet observation("SAT observation", record.data);
        emit(packetSentSignal, &observation);
    }
    emitQueueWait(record);
    emitQueueLength();
}

bool MarineSatMultiBearerGateway::canFinishStop() const
{
    return satBinding == SatBinding::CLOSED && MarineMultiBearerGateway::canFinishStop();
}

int64_t MarineSatMultiBearerGateway::getAdditionalAccountedRecords() const
{
    return MarineMultiBearerGateway::getAdditionalAccountedRecords() + satSuccess + satFailure + satOutstanding.has_value();
}

void MarineSatMultiBearerGateway::handleStartOperation(LifecycleOperation *operation)
{
    if (satRestartBlocked || satBinding != SatBinding::CLOSED)
        throw cRuntimeError("Cannot restart the selector without confirmation that its previous SAT binding closed");
    if (!gate("satSocketIn")->isPathOK() || !gate("satSocketOut")->isPathOK())
        throw cRuntimeError("Connect the selector's SAT socket to a dedicated local SAT service");
    MarineMultiBearerGateway::handleStartOperation(operation);
    satSocket = std::make_unique<VdeSocket>();
    satBinding = SatBinding::BINDING;
    satSocket->setServiceProtocol(vdes::sat::vdeSatProtocol);
    satSocket->setOutputGate(gate("satSocketOut"));
    satSocket->setCallback(&satCallbacks);
    satSocket->bind();
}

void MarineSatMultiBearerGateway::closeSatWhenBound()
{
    if (satBinding == SatBinding::BOUND) {
        satBinding = SatBinding::CLOSING;
        satSocket->close();
    }
}

void MarineSatMultiBearerGateway::handleStopOperation(LifecycleOperation *operation)
{
    MarineMultiBearerGateway::handleStopOperation(operation);
    closeSatWhenBound();
}

void MarineSatMultiBearerGateway::handleCrashOperation(LifecycleOperation *operation)
{
    MarineMultiBearerGateway::handleCrashOperation(operation);
    if (satOutstanding) {
        auto request = *satOutstanding;
        auto trace = satOutstandingTrace;
        satOutstanding.reset();
        satOutstandingTrace.reset();
        satAborted++;
        recordEvent(DISCARDED_ON_STOP);
        if (trace)
            emitBearerCompletion(marineobservation::BearerId::SAT, trace->first, trace->second, request, -1);
    }
    satRestartBlocked = satRestartBlocked || satBinding != SatBinding::CLOSED;
    if (satSocket)
        satSocket->destroy();
    satBinding = SatBinding::CLOSED;
}

void MarineSatMultiBearerGateway::handleMessageWhenUp(cMessage *message)
{
    if (!message->arrivedOn("satSocketIn"))
        MarineMultiBearerGateway::handleMessageWhenUp(message);
    else if (satBinding == SatBinding::CLOSED || !satSocket->belongsToSocket(message)) {
        satStaleIndication++;
        delete message;
    }
    else {
        const auto indication = dynamic_cast<const VdeServiceIndication *>(message);
        if (satBinding == SatBinding::CLOSING && indication && indication->getOperation() == VDE_CLOSE &&
            indication->getResult() != VDE_SUCCESS)
            throw cRuntimeError("Selector SAT close was not confirmed");
        satSocket->processMessage(message);
    }
}

void MarineSatMultiBearerGateway::handleMessageWhenDown(cMessage *message)
{
    if (message->arrivedOn("satSocketIn")) {
        satStaleIndication++;
        delete message;
    }
    else
        MarineMultiBearerGateway::handleMessageWhenDown(message);
}

void MarineSatMultiBearerGateway::satBound(VdeServiceResult result)
{
    if (result != VDE_SUCCESS)
        throw cRuntimeError("Selector SAT bind failed with result %d", result);
    satBinding = SatBinding::BOUND;
    if (operationalState == State::STOPPING_OPERATION)
        closeSatWhenBound();
    else
        rescheduleService();
}

void MarineSatMultiBearerGateway::satClosed()
{
    if (satOutstanding)
        throw cRuntimeError("Selector SAT closed before completing its outstanding request");
    satBinding = SatBinding::CLOSED;
    if (operationalState == State::STOPPING_OPERATION && canFinishStop())
        finishActiveOperation();
}

void MarineSatMultiBearerGateway::satCompleted(uint64_t request, VdeServiceResult result)
{
    if (satOutstanding != request) {
        satStaleIndication++;
        return;
    }
    satOutstanding.reset();
    auto trace = satOutstandingTrace;
    satOutstandingTrace.reset();
    satResults[result]++;
    if (result == VDE_SUCCESS)
        satSuccess++;
    else
        satFailure++;
    emit(satCompletionResultSignal, static_cast<intval_t>(result));
    if (trace)
        emitBearerCompletion(marineobservation::BearerId::SAT, trace->first, trace->second, request, static_cast<int>(result));
    rescheduleService();
}

void MarineSatMultiBearerGateway::finish()
{
    MarineMultiBearerGateway::finish();
    recordScalar("satSubmitted", satSubmitted);
    recordScalar("satSuccess", satSuccess);
    recordScalar("satFailure", satFailure);
    recordScalar("satAborted", satAborted);
    recordScalar("satDuplicate", satDuplicate);
    recordScalar("satOutstanding", satOutstanding.has_value());
    recordScalar("satStaleIndication", satStaleIndication);
    for (const auto& [result, count] : satResults)
        recordScalar(("satResult-" + std::to_string(result)).c_str(), count);
    ASSERT(satSubmitted == satSuccess + satFailure + satAborted + satOutstanding.has_value());
}

} // namespace inet
