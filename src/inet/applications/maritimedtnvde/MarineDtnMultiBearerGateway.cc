// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/dtn/BundleProtocolAgent.h"
#include "inet/applications/dtn/BundleRequest_m.h"
#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/applications/maritimedtn/MarineDtnLifetime.h"
#include "inet/applications/maritimevde/MarineMultiBearerGateway.h"

namespace inet {

using namespace dtn;

/**
 * @ingroup maritime_observations
 *
 * Adds bundle submission to the gateway's bearer choices so observations can wait for a later
 * contact.
 */
class MarineDtnMultiBearerGateway : public MarineMultiBearerGateway
{
  private:
    struct PendingAdmission {
        uint64_t requestId;
        uint64_t expectedCreationMs;
        uint32_t observationSource;
        uint64_t observationSequence;
        size_t bytes;
    };

    std::string dtnProducerId;
    std::string dtnDestination;
    std::vector<marineobservation::AvailabilityInterval> dtnAvailability;
    std::optional<PendingAdmission> dtnPending;
    bool preferDtn = true;
    int maxDtnAduBytes = 0;
    int64_t ticksPerMillisecond = 0;
    uint64_t epochOffsetMs = 0;
    uint64_t lastRequestId = 0;
    int64_t dtnHandoffs = 0;
    int64_t dtnAdmitted = 0;
    int64_t dtnRejected = 0;
    int64_t dtnUnknown = 0;
    int64_t dtnStaleResult = 0;

    std::optional<simtime_t> getNextDtnTime(const QueuedRecord& record) const;
    ServiceDecision previewDtnService() const;
    void submitDtnRecord(QueuedRecord record, uint64_t lifetimeMs, uint8_t readyMask, bool exact);
    void submitDtnHead(uint64_t lifetimeMs);
    void handleDtnResult(const BundleRequestResult& result);

  protected:
    virtual void initialize(int stage) override;
    virtual bool fitsAnyEgress(int bytes) const override;
    virtual std::optional<simtime_t> getNextServiceTime() const override;
    virtual void submitHead() override;
    virtual bool canFinishStop() const override;
    virtual int64_t getAdditionalAccountedRecords() const override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    virtual void handleMessageWhenUp(cMessage *message) override;
    virtual void handleMessageWhenDown(cMessage *message) override;
    virtual void finish() override;
};

Define_Module(MarineDtnMultiBearerGateway);

static const simsignal_t dtnHandoffSignal = cComponent::registerSignal("dtnHandoff");
static const simsignal_t dtnAdmittedSignal = cComponent::registerSignal("dtnAdmitted");
static const simsignal_t dtnRejectedSignal = cComponent::registerSignal("dtnRejected");
static const simsignal_t dtnUnknownSignal = cComponent::registerSignal("dtnUnknown");

void MarineDtnMultiBearerGateway::initialize(int stage)
{
    MarineMultiBearerGateway::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        bearerEstimates.push_back(marineobservation::readBearerEstimate(this, "dtn", marineobservation::BearerId::DTN, selectionConfig.adaptive));
        dtnProducerId = par("dtnProducerId").stringValue();
        dtnDestination = par("dtnDestination").stringValue();
        dtnAvailability = marineobservation::readAvailability(par("dtnAvailability"));
        preferDtn = par("preferDtn");
        const auto limit = par("maxDtnAduBytes").intValue();
        if (dtnProducerId.empty() || !BundleEncoding::isSupportedDestination(dtnDestination) ||
            maxRecordAge <= SIMTIME_ZERO || limit < MarineObservationCodec::HEADER_BYTES ||
            static_cast<uint64_t>(limit) > BundleEncoding::MAX_BUNDLE_BYTES || SimTime::getScaleExp() > -3)
            throw cRuntimeError("Invalid DTN observation lifetime, producer, service or ADU limit");
        maxDtnAduBytes = limit;
        ticksPerMillisecond = SimTime(1, SIMTIME_MS).raw();

        const auto request = gate("dtnRequestOut")->getPathEndGate();
        const auto result = gate("dtnResultIn")->getPathStartGate();
        const auto agent = dynamic_cast<BundleProtocolAgent *>(request->getOwnerModule());
        if (!agent || result->getOwnerModule() != agent ||
            std::string(request->getBaseName()) != "producerIn" ||
            std::string(result->getBaseName()) != "producerOut" ||
            request->getIndex() != result->getIndex())
            throw cRuntimeError("Connect matching DTN request and result gates on the local BPA");
        for (auto path = gate("dtnRequestOut"); path != request; path = path->getNextGate()) {
            if (path->getChannel())
                throw cRuntimeError("DTN observation admission must use a direct zero-delay request path");
        }
        const auto offset = agent->par("epochOffsetMs").intValue();
        if (offset <= 0)
            throw cRuntimeError("Invalid local BPA epoch offset");
        epochOffsetMs = offset;
    }
}

bool MarineDtnMultiBearerGateway::fitsAnyEgress(int bytes) const
{
    return bytes <= maxDtnAduBytes || MarineMultiBearerGateway::fitsAnyEgress(bytes);
}

std::optional<simtime_t> MarineDtnMultiBearerGateway::getNextDtnTime(const QueuedRecord& record) const
{
    if (dtnPending || record.data->getChunkLength().get<B>() > maxDtnAduBytes || !record.deadline)
        return std::nullopt;
    const auto next = marineobservation::getNextServiceTime(nextEligible, simTime(), dtnAvailability);
    if (!next || !marineobservation::computeDtnLifetimeMillis(*next, *record.deadline))
        return std::nullopt;
    return next;
}

MarineMultiBearerGateway::ServiceDecision MarineDtnMultiBearerGateway::previewDtnService() const
{
    if (queue.empty())
        return {};
    const auto index = selectQueuedRecord();
    auto decision = previewExactService(std::nullopt, getNextDtnTime(queue[index]), preferDtn);
    ASSERT(decision.index == index);
    return decision;
}

std::optional<simtime_t> MarineDtnMultiBearerGateway::getNextServiceTime() const
{
    if (exactRecordSelection)
        return previewDtnService().next;
    const auto dtn = getNextDtnTime(queue.front());
    const auto other = MarineMultiBearerGateway::getNextServiceTime();
    return !other ? dtn : !dtn ? other : std::min(*other, *dtn);
}

void MarineDtnMultiBearerGateway::submitHead()
{
    if (exactRecordSelection) {
        auto decision = previewDtnService();
        ASSERT(decision.disposition == ServiceDisposition::SUBMIT && decision.index);
        if (decision.bearer == marineobservation::BearerId::DTN) {
            const auto& selected = queue[*decision.index];
            const auto lifetime = marineobservation::computeDtnLifetimeMillis(simTime(), *selected.deadline);
            ASSERT(lifetime);
            submitDtnRecord(takeQueuedRecord(*decision.index), *lifetime, decision.readyMask, true);
        }
        else
            submitExactRecord(decision);
        return;
    }
    const auto& head = queue.front();
    const auto dtnReady = getNextDtnTime(head) == simTime();
    if (!dtnReady || (!preferDtn && MarineMultiBearerGateway::getNextServiceTime() == simTime())) {
        submitLegacyHead(dtnReady ? 8 : 0);
        return;
    }
    const auto lifetime = marineobservation::computeDtnLifetimeMillis(simTime(), *head.deadline);
    ASSERT(lifetime);
    submitDtnHead(*lifetime);
}

void MarineDtnMultiBearerGateway::submitDtnRecord(QueuedRecord record, uint64_t lifetimeMs, uint8_t readyMask, bool exact)
{
    if (lastRequestId == std::numeric_limits<uint64_t>::max())
        throw cRuntimeError("DTN observation request identity exhausted");
    const Packet observation("observation bundle ADU", record.data);
    const auto header = observation.peekAtFront<MarineObservationHeader>();
    const auto& bytes = staticPtrCast<const BytesChunk>(record.data)->getBytes();
    auto request = std::make_unique<BundleRequest>("observation bundle request");
    request->setProducerId(dtnProducerId.c_str());
    request->setDestination(dtnDestination.c_str());
    request->setRequestId(++lastRequestId);
    request->setLifetimeMs(lifetimeMs);
    request->setAduArraySize(bytes.size());
    for (size_t i = 0; i < bytes.size(); ++i)
        request->setAdu(i, bytes[i]);
    if (exact) {
        chargeSubmission();
        if (udpOldestFirstInterval != 0 && --submissionsUntilOldestFirst == 0)
            submissionsUntilOldestFirst = udpOldestFirstInterval;
        previousBearer = marineobservation::BearerId::DTN;
    }
    dtnPending = {lastRequestId, epochOffsetMs + simTime().raw() / ticksPerMillisecond,
                  header->getSourceId(), header->getSequence(), bytes.size()};
    send(request.release(), "dtnRequestOut");
    dtnHandoffs++;
    emitBearerHandoff(record, marineobservation::BearerId::DTN, lastRequestId, readyMask);
    emit(dtnHandoffSignal, &observation);
    emitQueueWait(record);
    emitQueueLength();
}

void MarineDtnMultiBearerGateway::submitDtnHead(uint64_t lifetimeMs)
{
    const auto& head = queue.front();
    const auto bytes = head.data->getChunkLength().get<B>();
    const auto readyMask = static_cast<uint8_t>(8 |
        (getNextUdpTime(bytes) == simTime() ? 1 : 0) |
        (getNextTerTime(bytes) == simTime() ? 2 : 0));
    submitDtnRecord(takeHeadForSubmission(), lifetimeMs, readyMask, false);
}

bool MarineDtnMultiBearerGateway::canFinishStop() const
{
    return !dtnPending && MarineMultiBearerGateway::canFinishStop();
}

int64_t MarineDtnMultiBearerGateway::getAdditionalAccountedRecords() const
{
    return MarineMultiBearerGateway::getAdditionalAccountedRecords() +
           static_cast<int64_t>(dtnPending.has_value()) + dtnAdmitted + dtnUnknown;
}

void MarineDtnMultiBearerGateway::handleCrashOperation(LifecycleOperation *operation)
{
    MarineMultiBearerGateway::handleCrashOperation(operation);
    if (dtnPending) {
        const auto aborted = *dtnPending;
        dtnPending.reset();
        dtnUnknown++;
        emitBearerCompletion(marineobservation::BearerId::DTN, aborted.observationSource,
                aborted.observationSequence, aborted.requestId, -1);
        emit(dtnUnknownSignal, 1L);
    }
}

void MarineDtnMultiBearerGateway::handleMessageWhenUp(cMessage *message)
{
    if (!message->arrivedOn("dtnResultIn"))
        MarineMultiBearerGateway::handleMessageWhenUp(message);
    else {
        const std::unique_ptr<cMessage> owner(message);
        handleDtnResult(*check_and_cast<BundleRequestResult *>(message));
    }
}

void MarineDtnMultiBearerGateway::handleMessageWhenDown(cMessage *message)
{
    if (message->arrivedOn("dtnResultIn")) {
        dtnStaleResult++;
        delete message;
    }
    else
        MarineMultiBearerGateway::handleMessageWhenDown(message);
}

void MarineDtnMultiBearerGateway::handleDtnResult(const BundleRequestResult& result)
{
    if (!dtnPending || dtnPending->requestId != result.getRequestId()) {
        dtnStaleResult++;
        return;
    }
    const auto pending = *dtnPending;
    dtnPending.reset();
    EV_INFO << "DTN admission result for observation (" << pending.observationSource << ", "
            << pending.observationSequence << ") with " << pending.bytes << " ADU bytes" << endl;
    if (result.getOutcome() == BUNDLE_ACCEPTED) {
        if (result.getCreationMs() != pending.expectedCreationMs)
            throw cRuntimeError("BPA creation time does not match the DTN handoff bucket");
        dtnAdmitted++;
        emitBearerCompletion(marineobservation::BearerId::DTN, pending.observationSource,
                pending.observationSequence, pending.requestId, static_cast<int>(result.getOutcome()));
        emit(dtnAdmittedSignal, 1L);
    }
    else {
        recordEvent(LOCAL_DROP);
        dtnRejected++;
        emitBearerCompletion(marineobservation::BearerId::DTN, pending.observationSource,
                pending.observationSequence, pending.requestId, static_cast<int>(result.getOutcome()));
        emit(dtnRejectedSignal, 1L);
    }
    if (operationalState == State::STOPPING_OPERATION && canFinishStop())
        finishActiveOperation();
    else
        rescheduleService();
}

void MarineDtnMultiBearerGateway::finish()
{
    MarineMultiBearerGateway::finish();
    const auto pending = static_cast<int64_t>(dtnPending.has_value());
    ASSERT(dtnHandoffs == pending + dtnAdmitted + dtnRejected + dtnUnknown);
    recordScalar("dtnHandoffs", dtnHandoffs);
    recordScalar("dtnPending", pending);
    recordScalar("dtnAdmitted", dtnAdmitted);
    recordScalar("dtnRejected", dtnRejected);
    recordScalar("dtnUnknown", dtnUnknown);
    recordScalar("dtnStaleResult", dtnStaleResult);
}

} // namespace inet
