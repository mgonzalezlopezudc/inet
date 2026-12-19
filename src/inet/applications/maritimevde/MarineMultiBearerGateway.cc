// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/maritimevde/MarineMultiBearerGateway.h"

#include "inet/applications/maritimevde/MarineVdeTerProfile.h"
#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/applications/maritime/MarineObservationAck.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/common/L4PortTag_m.h"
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

MarineMultiBearerGateway::~MarineMultiBearerGateway()
{
    unsubscribeAll();
    cancelAndDelete(feedbackTimer);
}

void MarineMultiBearerGateway::resetFeedback()
{
    if (feedbackTimer) {
        cancelEvent(feedbackTimer);
        attempts.clear();
        bearerEstimates = initialEstimates;
    }
}

void MarineMultiBearerGateway::trackHandoff(const QueuedRecord& record, marineobservation::BearerId bearer)
{
    expireFeedback();
    auto header = record.data->peek<MarineObservationHeader>(Chunk::ForwardIterator(B(0)), B(MarineObservationCodec::HEADER_BYTES));
    auto identity = std::make_pair(header->getSourceId(), header->getSequence());
    auto prior = attempts.find(identity);
    if (prior != attempts.end()) {
        // A receipt cannot attribute two identical in-flight copies to a path.
        prior->second.wire = nullptr;
        ambiguousHandoffs++;
        return;
    }
    if (attempts.size() >= static_cast<size_t>(par("feedbackCapacity").intValue()))
        throw cRuntimeError("Observation feedback history exhausted");
    const auto deadline = record.deadline.value();
    const auto timeout = simTime() + std::min(simtime_t(par("feedbackTimeout")), deadline - simTime());
    attempts.emplace(identity, Attempt{bearer, simTime(), timeout, deadline, staticPtrCast<const BytesChunk>(record.data)});
    if (!feedbackTimer->isScheduled() || feedbackTimer->getArrivalTime() > timeout)
        rescheduleAt(timeout, feedbackTimer);
}

void MarineMultiBearerGateway::updateEstimate(Attempt& attempt, bool success)
{
    const double weight = par("feedbackWeight");
    const simtime_t elapsed = (success ? simTime() : attempt.timeout) - attempt.start;
    const double power = par("feedbackActivePower");
    for (auto& estimate : bearerEstimates) {
        if (estimate.id != attempt.bearer)
            continue;
        estimate.probability += weight * (static_cast<double>(success) - estimate.probability);
        if (success)
            estimate.delay += (elapsed - estimate.delay) * weight;
        if (power > 0)
            estimate.energy += weight * (power * elapsed.dbl() - estimate.energy);
        break;
    }
    success ? ++timelyReceipts : ++confirmationTimeouts;
    // Keep an identity guard until the original lifetime expires.
    attempt.wire = nullptr;
}

void MarineMultiBearerGateway::expireFeedback()
{
    std::optional<simtime_t> next;
    for (auto it = attempts.begin(); it != attempts.end(); ) {
        auto& attempt = it->second;
        if (attempt.wire && simTime() >= attempt.timeout)
            updateEstimate(attempt, false);
        if (simTime() >= attempt.deadline)
            it = attempts.erase(it);
        else {
            const auto time = attempt.wire ? attempt.timeout : attempt.deadline;
            if (!next || time < *next)
                next = time;
            ++it;
        }
    }
    if (next)
        rescheduleAt(*next, feedbackTimer);
}

void MarineMultiBearerGateway::socketDataArrived(UdpSocket *socket, Packet *packet)
{
    if (!feedbackPort || socket != &outputSocket) {
        MarineObservationGateway::socketDataArrived(socket, packet);
        return;
    }
    std::unique_ptr<Packet> owned(packet);
    auto address = packet->findTag<L3AddressInd>();
    auto port = packet->findTag<L4PortInd>();
    if (accepting && address && port && address->getSrcAddress() == destination &&
        port->getSrcPort() == feedbackPort && packet->getDataLength() == B(MarineObservationCodec::HEADER_BYTES - 2)) {
        auto data = packet->peekDataAsBytes();
        const auto& bytes = data->getBytes();
        // The acknowledgment preserves the network-order observation identity.
        uint32_t source = 0;
        uint64_t sequence = 0;
        for (size_t i = 1; i < 5; i++)
            source = (source << 8) | bytes[i];
        for (size_t i = 5; i < 13; i++)
            sequence = (sequence << 8) | bytes[i];
        auto it = attempts.find({source, sequence});
        if (it != attempts.end() && it->second.wire && simTime() < it->second.timeout &&
            bytes == marineobservation::acknowledgment(*it->second.wire)) {
            updateEstimate(it->second, true);
            rescheduleService();
            return;
        }
    }
    ignoredReceipts++;
}

void MarineMultiBearerGateway::receiveSignal(cComponent *source, simsignal_t, cObject *value, cObject *)
{
    Enter_Method_Silent();
    if (!accepting || std::find(feedbackSinks.begin(), feedbackSinks.end(), source) == feedbackSinks.end())
        return;
    auto packet = check_and_cast<Packet *>(value);
    simtime_t creation;
    auto header = MarineObservationCodec::readHeader(*packet, maxPayloadBytes, simTime(), creation);
    if (!header)
        return;
    auto it = attempts.find({header->getSourceId(), header->getSequence()});
    if (it != attempts.end() && it->second.wire && simTime() < it->second.timeout &&
        it->second.wire->getBytes() == packet->peekDataAsBytes()->getBytes()) {
        updateEstimate(it->second, true);
        rescheduleService();
    }
}

void MarineMultiBearerGateway::emitBearerHandoff(const QueuedRecord& record, marineobservation::BearerId bearer,
        std::optional<uint64_t> requestId, uint8_t readyMask)
{
    if (feedbackTimer)
        trackHandoff(record, bearer);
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
        if (satellite)
            satellite->initialize();
        auto port = par("feedbackPort").intValue();
        if (port < 0 || port > 65535 || (port && *par("feedbackSinks").stringValue()))
            throw cRuntimeError("Set feedbackPort to a valid UDP port or configure feedbackSinks, never both");
        feedbackPort = port;
        if (par("diversifyCopies").boolValue() && (!selectionConfig.adaptive || (!feedbackPort && !*par("feedbackSinks").stringValue())))
            throw cRuntimeError("Copy diversity requires adaptive selection and feedback");
        if (feedbackPort || *par("feedbackSinks").stringValue()) {
            double weight = par("feedbackWeight");
            double power = par("feedbackActivePower");
            if (!selectionConfig.adaptive || maxRecordAge <= SIMTIME_ZERO || !(weight > 0 && weight < 1) ||
                !std::isfinite(power) || power < 0 || simtime_t(par("feedbackTimeout")) <= SIMTIME_ZERO ||
                par("feedbackCapacity").intValue() <= 0)
                throw cRuntimeError("Online feedback requires adaptive selection, a deadline, positive timeout and capacity, and weight in (0,1)");
            cStringTokenizer paths(par("feedbackSinks").stringValue());
            if (!feedbackPort && !paths.hasMoreTokens())
                throw cRuntimeError("Missing observation sink paths");
            while (paths.hasMoreTokens()) {
                auto sink = getModuleByPath(paths.nextToken());
                if (!sink->isSimple())
                    throw cRuntimeError("Expected a simple observation sink module for feedback");
                feedbackSinks.push_back(sink);
                sink->subscribe(packetReceivedSignal, this);
            }
            feedbackTimer = new cMessage("Observation confirmation timeout");
            feedbackTimer->setSchedulingPriority(-1);
        }
    }
    else if (stage == INITSTAGE_LAST && feedbackTimer)
        initialEstimates = bearerEstimates;
}

bool MarineMultiBearerGateway::fitsAnyEgress(int bytes) const
{
    return fitsUdpEgress(bytes) || bytes <= maritimevde::MAX_TER_RECORD_BYTES || (satellite && satellite->fits(bytes));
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
        return queue.empty() ? std::nullopt : previewExactService(selectQueuedRecord()).next;
    auto bytes = queue.front().data->getChunkLength().get<B>();
    auto udp = getNextUdpTime(bytes);
    auto ter = getNextTerTime(bytes);
    auto next = !udp ? ter : !ter ? udp : std::min(*udp, *ter);
    if (satellite) {
        if (satellite->isDuplicate(queue.front()))
            return simTime();
        auto sat = satellite->getNextTime(queue.front());
        if (sat && (!next || *sat < *next))
            next = sat;
    }
    return next;
}

void MarineMultiBearerGateway::submitHead()
{
    if (exactRecordSelection) {
        submitExactRecord(previewExactService(selectQueuedRecord()));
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
    if (satellite) {
        if (satellite->isDuplicate(queue.front())) {
            satellite->discardDuplicate(0);
            return;
        }
        if (satellite->getNextTime(queue.front()) == simTime()) {
            readyMask |= 4;
            if (!udpReady && !vdeReady) {
                satellite->submit(takeHeadForSubmission(), readyMask);
                return;
            }
        }
    }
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
        size_t index, std::optional<simtime_t> dtn, bool preferDtn) const
{
    ASSERT(index < queue.size());
    const auto& record = queue[index];
    if (satellite && satellite->isDuplicate(record))
        return {index, ServiceDisposition::DROP_DUPLICATE, std::nullopt, simTime()};
    auto sat = satellite ? satellite->getNextTime(record) : std::nullopt;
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
        if (selected && par("diversifyCopies").boolValue()) {
            auto header = record.data->peek<MarineObservationHeader>(Chunk::ForwardIterator(B(0)), B(MarineObservationCodec::HEADER_BYTES));
            auto prior = attempts.find({header->getSourceId(), header->getSequence()});
            if (prior != attempts.end() && prior->second.bearer == *selected && prior->second.wire &&
                simTime() < prior->second.timeout && prior->second.wire->getBytes() == staticPtrCast<const BytesChunk>(record.data)->getBytes()) {
                // Preserve service on the original path if every alternative would miss the deadline.
                for (auto& estimate : estimates)
                    if (estimate.id == *selected)
                        estimate.ready = false;
                auto alternate = marineobservation::selectBearer(estimates, simTime(), record.deadline,
                        selectionConfig.metric, selectionConfig.energyFloor, selectionConfig.margin, previousBearer);
                if (alternate)
                    selected = alternate;
            }
        }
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
    if (decision.disposition == ServiceDisposition::DROP_DUPLICATE) {
        satellite->discardDuplicate(*decision.index);
        return;
    }
    ASSERT(decision.index && decision.bearer && decision.disposition == ServiceDisposition::SUBMIT);
    auto record = takeQueuedRecord(*decision.index);
    auto traceRecord = record;
    chargeSubmission();
    previousBearer = decision.bearer;
    if (*decision.bearer == marineobservation::BearerId::UDP) {
        submitUdpRecord(std::move(record));
        emitBearerHandoff(traceRecord, marineobservation::BearerId::UDP, std::nullopt, decision.readyMask);
    }
    else if (*decision.bearer == marineobservation::BearerId::SAT) {
        if (udpOldestFirstInterval != 0 && --submissionsUntilOldestFirst == 0)
            submissionsUntilOldestFirst = udpOldestFirstInterval;
        satellite->submit(record, decision.readyMask);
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
    return MarineObservationGateway::canFinishStop() && terState == TerState::CLOSED && (!satellite || satellite->isClosed());
}

void MarineMultiBearerGateway::handleStartOperation(LifecycleOperation *operation)
{
    if (feedbackTimer && !initialEstimates.empty())
        resetFeedback();
    if (satellite)
        satellite->checkStart();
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
    if (satellite)
        satellite->bind();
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
    resetFeedback();
    MarineObservationGateway::handleStopOperation(operation);
    closeTerWhenBound();
    if (satellite)
        satellite->closeWhenBound();
}

void MarineMultiBearerGateway::handleCrashOperation(LifecycleOperation *operation)
{
    resetFeedback();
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
        closeTerWhenBound();
    else {
        if (terSocket)
            terSocket->destroy();
        terState = TerState::CLOSED;
    }
    if (satellite)
        satellite->crash();
}

void MarineMultiBearerGateway::countStaleIndication()
{
    vdeStaleIndication++;
    emit(vdeStaleIndicationSignal, 1L);
}

void MarineMultiBearerGateway::handleMessageWhenUp(cMessage *message)
{
    if (message == feedbackTimer) {
        expireFeedback();
        rescheduleService();
    }
    else if (satellite && message->arrivedOn("satSocketIn"))
        satellite->processMessage(message, true);
    else if (!message->arrivedOn("vdeSocketIn"))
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
    if (satellite && message->arrivedOn("satSocketIn"))
        satellite->processMessage(message, false);
    else if (message->arrivedOn("vdeSocketIn")) {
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
    return getTerAccountedRecords() + (satellite ? satellite->getAccountedRecords() : 0);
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
    if (feedbackTimer) {
        recordScalar("timelyReceipts", timelyReceipts);
        if (feedbackPort)
            recordScalar("ignoredReceipts", ignoredReceipts);
        recordScalar("confirmationTimeouts", confirmationTimeouts);
        recordScalar("ambiguousHandoffs", ambiguousHandoffs);
        for (const auto& estimate : bearerEstimates) {
            auto prefix = std::string("bearer") + std::to_string(static_cast<int>(estimate.id));
            recordScalar((prefix + "Probability").c_str(), estimate.probability);
            recordScalar((prefix + "Delay").c_str(), estimate.delay.dbl(), "s");
            recordScalar((prefix + "Energy").c_str(), estimate.energy, "J");
        }
    }
    ASSERT(vdeSubmitted == getTerAccountedRecords() + vdeAborted);
    if (satellite)
        satellite->finish();
}

} // namespace inet
