// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/maritimevde/MarineMultiBearerGateway.h"

#include "inet/applications/maritimevde/MarineVdeTerProfile.h"
#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/common/Simsignals.h"
#include "inet/common/lifecycle/LifecycleOperation.h"

namespace inet {

using namespace vdes::ter;

Define_Module(MarineMultiBearerGateway);
Register_Class(MarineBearerEvent);

static const simsignal_t vdeSubmittedSignal = cComponent::registerSignal("vdeSubmitted");
static const simsignal_t vdeCompletedSuccessSignal = cComponent::registerSignal("vdeCompletedSuccess");
static const simsignal_t vdeCompletedFailureSignal = cComponent::registerSignal("vdeCompletedFailure");
static const simsignal_t vdeCompletionResultSignal = cComponent::registerSignal("vdeCompletionResult");
static const simsignal_t vdeStaleIndicationSignal = cComponent::registerSignal("vdeStaleIndication");
static const simsignal_t bearerHandoffSignal = cComponent::registerSignal("bearerHandoff");
static const simsignal_t bearerCompletionSignal = cComponent::registerSignal("bearerCompletion");

void MarineMultiBearerGateway::emitBearerHandoff(const QueuedRecord& record, marineobservation::BearerId bearer,
        std::optional<uint64_t> requestId, uint8_t readyMask)
{
    if (hasListeners(bearerHandoffSignal)) {
        const auto header = record.data->peek<MarineObservationHeader>(Chunk::ForwardIterator(B(0)), B(MarineObservationCodec::HEADER_BYTES));
        MarineBearerEvent event(bearer, header->getSourceId(), header->getSequence(), requestId, std::nullopt, readyMask, record.data);
        emit(bearerHandoffSignal, &event);
    }
}

void MarineMultiBearerGateway::emitBearerCompletion(marineobservation::BearerId bearer, uint32_t sourceId,
        uint64_t sequence, uint64_t requestId, int result)
{
    if (hasListeners(bearerCompletionSignal)) {
        MarineBearerEvent event(bearer, sourceId, sequence, requestId, result, 0, nullptr);
        emit(bearerCompletionSignal, &event);
    }
}

void MarineMultiBearerGateway::initialize(int stage)
{
    MarineObservationGateway::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        if (egressIpv4Mtu == 0)
            throw cRuntimeError("A multi-bearer observation gateway requires an explicit egressIpv4Mtu");
        shoreStationId = maritimevde::readStationId(par("shoreStationId"));
        preferVde = par("preferVde");
        vdeAvailability = marineobservation::readAvailability(par("vdeAvailability"));
        exactRecordSelection = par("exactRecordSelection");
        selectionConfig = marineobservation::readBearerSelectionConfig(this);
        if (udpOldestFirstInterval && !exactRecordSelection)
            throw cRuntimeError("Multi-bearer deadline ordering requires exactRecordSelection");
        if (selectionConfig.adaptive && !exactRecordSelection)
            throw cRuntimeError("Adaptive bearer selection requires exactRecordSelection");
        bearerEstimates = {
            marineobservation::readBearerEstimate(this, "udp", marineobservation::BearerId::UDP, selectionConfig.adaptive),
            marineobservation::readBearerEstimate(this, "ter", marineobservation::BearerId::TER, selectionConfig.adaptive)
        };
    }
}

bool MarineMultiBearerGateway::fitsAnyEgress(int bytes) const
{
    return fitsUdpEgress(bytes) || bytes <= maritimevde::MAX_TER_RECORD_BYTES;
}

std::optional<simtime_t> MarineMultiBearerGateway::getNextUdpTime(int bytes) const
{
    if (!fitsUdpEgress(bytes) || !outputSocket.isOpen() || !gate("socketOut")->isPathOK())
        return std::nullopt;
    return MarineObservationGateway::getNextServiceTime();
}

std::optional<simtime_t> MarineMultiBearerGateway::getNextTerTime(int bytes) const
{
    if (bytes > maritimevde::MAX_TER_RECORD_BYTES || terState != TerState::BOUND ||
        outstanding || !gate("vdeSocketOut")->isPathOK())
        return std::nullopt;
    return marineobservation::getNextServiceTime(nextEligible, simTime(), vdeAvailability);
}

std::optional<simtime_t> MarineMultiBearerGateway::getNextServiceTime() const
{
    if (exactRecordSelection)
        return previewExactService().next;
    auto bytes = queue.front().data->getChunkLength().get<B>();
    auto udp = getNextUdpTime(bytes);
    auto ter = getNextTerTime(bytes);
    return !udp ? ter : !ter ? udp : std::min(*udp, *ter);
}

void MarineMultiBearerGateway::submitHead()
{
    if (exactRecordSelection) {
        auto decision = previewExactService();
        ASSERT(decision.disposition == ServiceDisposition::SUBMIT);
        submitExactRecord(decision);
        return;
    }
    submitLegacyHead();
}

void MarineMultiBearerGateway::submitLegacyHead(uint8_t extraReadyMask)
{
    auto bytes = queue.front().data->getChunkLength().get<B>();
    bool udpReady = getNextUdpTime(bytes) == simTime();
    bool vdeReady = getNextTerTime(bytes) == simTime();
    uint8_t readyMask = extraReadyMask | (udpReady ? 1 : 0) | (vdeReady ? 2 : 0);
    ASSERT(udpReady || vdeReady);
    if (udpReady && (!vdeReady || !preferVde)) {
        auto record = queue.front();
        MarineObservationGateway::submitHead();
        emitBearerHandoff(record, marineobservation::BearerId::UDP, std::nullopt, readyMask);
        return;
    }
    auto record = takeHeadForSubmission();
    auto data = staticPtrCast<const BytesChunk>(record.data);
    outstanding = terSocket->sendShortData(shoreStationId, data->getBytes(), VDE_SHORT_ACKNOWLEDGED,
                                            record.deadline.value_or(SIMTIME_ZERO));
    const auto header = record.data->peek<MarineObservationHeader>(Chunk::ForwardIterator(B(0)), B(MarineObservationCodec::HEADER_BYTES));
    outstandingTrace = PendingTrace{header->getSourceId(), header->getSequence()};
    vdeSubmitted++;
    emitBearerHandoff(record, marineobservation::BearerId::TER, outstanding, readyMask);
    emit(vdeSubmittedSignal, 1L);
    if (hasListeners(packetSentSignal)) {
        Packet observation("observation", record.data);
        emit(packetSentSignal, &observation);
    }
    emitQueueWait(record);
    emitQueueLength();
}

MarineMultiBearerGateway::ServiceDecision MarineMultiBearerGateway::previewExactService(
        std::optional<simtime_t> sat, std::optional<simtime_t> dtn, bool preferDtn) const
{
    if (queue.empty())
        return {};
    const auto index = selectQueuedRecord();
    const auto& record = queue[index];
    auto bytes = record.data->getChunkLength().get<B>();
    auto udp = getNextUdpTime(bytes);
    auto ter = getNextTerTime(bytes);
    bool udpReady = udp == simTime();
    bool terReady = ter == simTime();
    bool satReady = sat == simTime();
    bool dtnReady = dtn == simTime();
    uint8_t readyMask = (udpReady ? 1 : 0) | (terReady ? 2 : 0) | (satReady ? 4 : 0) | (dtnReady ? 8 : 0);
    std::optional<marineobservation::BearerId> selected;
    if (selectionConfig.adaptive) {
        auto estimates = bearerEstimates;
        for (auto& estimate : estimates) {
            if (estimate.id == marineobservation::BearerId::UDP)
                estimate.ready = udpReady;
            else if (estimate.id == marineobservation::BearerId::TER)
                estimate.ready = terReady;
            else if (estimate.id == marineobservation::BearerId::SAT)
                estimate.ready = satReady;
            else if (estimate.id == marineobservation::BearerId::DTN)
                estimate.ready = dtnReady;
        }
        selected = marineobservation::selectBearer(estimates, simTime(), record.deadline,
                selectionConfig.metric, selectionConfig.energyFloor, selectionConfig.margin, previousBearer);
    }
    else if (dtnReady && preferDtn)
        selected = marineobservation::BearerId::DTN;
    else if (udpReady || terReady)
        selected = udpReady && (!terReady || !preferVde) ? marineobservation::BearerId::UDP : marineobservation::BearerId::TER;
    else if (satReady)
        selected = marineobservation::BearerId::SAT;
    else if (dtnReady)
        selected = marineobservation::BearerId::DTN;
    if (selected)
        return {index, ServiceDisposition::SUBMIT, selected, simTime(), readyMask};
    std::optional<simtime_t> next;
    for (auto candidate : {udp, ter, sat, dtn})
        if (candidate && *candidate > simTime() && (!next || *candidate < *next))
            next = candidate;
    return {index, ServiceDisposition::WAIT, std::nullopt, next, readyMask};
}

void MarineMultiBearerGateway::submitExactRecord(const ServiceDecision& decision)
{
    ASSERT(decision.index && decision.bearer && decision.disposition == ServiceDisposition::SUBMIT);
    auto record = takeQueuedRecord(*decision.index);
    auto traceRecord = record;
    chargeSubmission();
    previousBearer = decision.bearer;
    if (*decision.bearer == marineobservation::BearerId::UDP) {
        submitUdpRecord(std::move(record));
        emitBearerHandoff(traceRecord, marineobservation::BearerId::UDP, std::nullopt, decision.readyMask);
    }
    else {
        auto data = staticPtrCast<const BytesChunk>(record.data);
        outstanding = terSocket->sendShortData(shoreStationId, data->getBytes(), VDE_SHORT_ACKNOWLEDGED,
                record.deadline.value_or(SIMTIME_ZERO));
        const auto header = record.data->peek<MarineObservationHeader>(Chunk::ForwardIterator(B(0)), B(MarineObservationCodec::HEADER_BYTES));
        outstandingTrace = PendingTrace{header->getSourceId(), header->getSequence()};
        if (udpOldestFirstInterval != 0 && --submissionsUntilOldestFirst == 0)
            submissionsUntilOldestFirst = udpOldestFirstInterval;
        vdeSubmitted++;
        emitBearerHandoff(record, marineobservation::BearerId::TER, outstanding, decision.readyMask);
        emit(vdeSubmittedSignal, 1L);
        if (hasListeners(packetSentSignal)) {
            Packet observation("observation", record.data);
            emit(packetSentSignal, &observation);
        }
        emitQueueWait(record);
        emitQueueLength();
    }
}

bool MarineMultiBearerGateway::canFinishStop() const
{
    return MarineObservationGateway::canFinishStop() && terState == TerState::CLOSED;
}

void MarineMultiBearerGateway::handleStartOperation(LifecycleOperation *operation)
{
    previousBearer.reset();
    if (restartBlocked)
        throw cRuntimeError("Cannot restart the gateway without confirmation that its previous TER binding was closed");
    if (!gate("vdeSocketIn")->isPathOK() || !gate("vdeSocketOut")->isPathOK())
        throw cRuntimeError("Connect the gateway's dedicated TER command and indication gates");
    MarineObservationGateway::handleStartOperation(operation);
    terSocket = std::make_unique<VdeSocket>();
    terSocket->setCallback(this);
    terSocket->setOutputGate(gate("vdeSocketOut"));
    terState = TerState::BINDING;
    terSocket->bind();
}

void MarineMultiBearerGateway::closeTerWhenBound()
{
    if (terState == TerState::BOUND) {
        terState = TerState::CLOSING;
        terSocket->close();
    }
}

void MarineMultiBearerGateway::handleStopOperation(LifecycleOperation *operation)
{
    MarineObservationGateway::handleStopOperation(operation);
    closeTerWhenBound();
}

void MarineMultiBearerGateway::handleCrashOperation(LifecycleOperation *operation)
{
    MarineObservationGateway::handleCrashOperation(operation);
    if (outstanding) {
        auto requestId = *outstanding;
        auto trace = outstandingTrace;
        outstanding.reset();
        outstandingTrace.reset();
        vdeAborted++;
        recordEvent(DISCARDED_ON_STOP);
        if (trace)
            emitBearerCompletion(marineobservation::BearerId::TER, trace->sourceId, trace->sequence, requestId, -1);
    }
    restartBlocked = true;
    if (operationalState == State::CRASHING_OPERATION && operation->getRootModule() == this &&
        terState == TerState::BOUND && gate("vdeSocketOut")->isPathOK() && gate("vdeSocketIn")->isPathOK())
    {
        closeTerWhenBound();
        return;
    }
    if (terSocket)
        terSocket->destroy();
    terState = TerState::CLOSED;
}

void MarineMultiBearerGateway::countStaleIndication()
{
    vdeStaleIndication++;
    emit(vdeStaleIndicationSignal, 1L);
}

void MarineMultiBearerGateway::handleMessageWhenUp(cMessage *message)
{
    if (!message->arrivedOn("vdeSocketIn"))
        MarineObservationGateway::handleMessageWhenUp(message);
    else if (terState == TerState::CLOSED || !terSocket->belongsToSocket(message)) {
        countStaleIndication();
        delete message;
    }
    else
        terSocket->processMessage(message);
}

void MarineMultiBearerGateway::handleMessageWhenDown(cMessage *message)
{
    if (message->arrivedOn("vdeSocketIn")) {
        const auto indication = dynamic_cast<const VdeServiceIndication *>(message);
        // A crash accounts for the outstanding request immediately. Only the
        // original socket's successful close confirmation can allow restart.
        if (restartBlocked && terState == TerState::CLOSING && indication &&
            indication->getOperation() == VDE_CLOSE && indication->getResult() == VDE_SUCCESS &&
            terSocket->belongsToSocket(message))
        {
            terSocket->destroy();
            terState = TerState::CLOSED;
            restartBlocked = false;
        }
        else
            countStaleIndication();
        delete message;
    }
    else
        MarineObservationGateway::handleMessageWhenDown(message);
}

void MarineMultiBearerGateway::socketBound(VdeServiceResult result)
{
    if (result != VDE_SUCCESS)
        throw cRuntimeError("Selector TER bind failed with result %d", result);
    terState = TerState::BOUND;
    if (operationalState == State::STOPPING_OPERATION)
        closeTerWhenBound();
    else
        rescheduleService();
}

void MarineMultiBearerGateway::socketClosed()
{
    ASSERT(!outstanding);
    terState = TerState::CLOSED;
    if (operationalState == State::STOPPING_OPERATION && canFinishStop())
        finishActiveOperation();
}

void MarineMultiBearerGateway::sendCompleted(uint64_t requestId, VdeServiceResult result)
{
    if (outstanding != requestId) {
        countStaleIndication();
        return;
    }
    outstanding.reset();
    auto trace = outstandingTrace;
    outstandingTrace.reset();
    if (result == VDE_SUCCESS) {
        vdeCompletedSuccess++;
        emit(vdeCompletedSuccessSignal, 1L);
    }
    else {
        vdeCompletedFailure++;
        emit(vdeCompletedFailureSignal, 1L);
    }
    emit(vdeCompletionResultSignal, static_cast<intval_t>(result));
    if (trace)
        emitBearerCompletion(marineobservation::BearerId::TER, trace->sourceId, trace->sequence, requestId, static_cast<int>(result));
    rescheduleService();
}

int64_t MarineMultiBearerGateway::getTerAccountedRecords() const
{
    return static_cast<int64_t>(outstanding.has_value()) + vdeCompletedSuccess + vdeCompletedFailure;
}

int64_t MarineMultiBearerGateway::getAdditionalAccountedRecords() const
{
    return getTerAccountedRecords();
}

void MarineMultiBearerGateway::finish()
{
    MarineObservationGateway::finish();
    recordScalar("vdeSubmitted", vdeSubmitted);
    recordScalar("vdeCompletedSuccess", vdeCompletedSuccess);
    recordScalar("vdeCompletedFailure", vdeCompletedFailure);
    recordScalar("vdeOutstanding", outstanding.has_value() ? 1 : 0);
    recordScalar("vdeAborted", vdeAborted);
    recordScalar("vdeStaleIndication", vdeStaleIndication);
    ASSERT(vdeSubmitted == getTerAccountedRecords() + vdeAborted);
}

} // namespace inet
