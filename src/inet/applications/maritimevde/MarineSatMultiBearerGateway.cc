// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/maritimevde/MarineMultiBearerGateway.h"

#include <algorithm>

#include "inet/applications/maritime/MarineObservationCodec.h"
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
 * Selects the same gateway with the additional allocated SAT socket.
 */
class MarineSatMultiBearerGateway : public MarineMultiBearerGateway
{
  public:
    MarineSatMultiBearerGateway() { enableSatelliteService(); }
};

Define_Module(MarineSatMultiBearerGateway);

void MarineMultiBearerGateway::SatelliteService::initialize()
{
    owner.bearerEstimates.push_back(marineobservation::readBearerEstimate(&owner, "sat", marineobservation::BearerId::SAT, owner.selectionConfig.adaptive));
    auto configuredDestination = owner.par("satDestinationId").intValue();
    auto configuredLimit = owner.par("maxSatRecordBytes").intValue();
    auto configuredHistory = owner.par("satHistoryCapacity").intValue();
    satAvailability = marineobservation::readAvailability(owner.par("satAvailability"));
    if (configuredDestination <= 0 || configuredDestination > UINT32_MAX ||
        configuredLimit < MarineObservationCodec::HEADER_BYTES ||
        configuredLimit > VdeTerUnsignedSegment::MAX_PAYLOAD_BYTES || configuredHistory <= 0 ||
        satAvailability.empty() || owner.maxRecordAge <= SIMTIME_ZERO)
        throw cRuntimeError("SAT selection requires a destination, bounded record and history sizes, contact windows and a positive record age");
    destinationId = configuredDestination;
    satRecordLimit = configuredLimit;
    satHistoryCapacity = configuredHistory;
}

MarineMultiBearerGateway::SatelliteService::Identity MarineMultiBearerGateway::SatelliteService::readIdentity(const QueuedRecord& record)
{
    const auto header = record.data->peek<MarineObservationHeader>(Chunk::ForwardIterator(B(0)), B(MarineObservationCodec::HEADER_BYTES));
    return {header->getSourceId(), header->getSequence()};
}

bool MarineMultiBearerGateway::SatelliteService::isDuplicate(const QueuedRecord& record) const
{
    if (satHistory.empty())
        return false;
    const auto it = satHistory.find(readIdentity(record));
    return it != satHistory.end() && it->second > simTime();
}

std::optional<simtime_t> MarineMultiBearerGateway::SatelliteService::getNextTime(const QueuedRecord& record) const
{
    if (record.data->getChunkLength().get<B>() > satRecordLimit || satOutstanding ||
        satBinding != SatBinding::BOUND || !owner.gate("satSocketOut")->isPathOK() || !record.deadline)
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
    const auto next = marineobservation::getNextServiceTime(owner.nextEligible, ready, satAvailability);
    return next && *next < *record.deadline ? next : std::nullopt;
}

void MarineMultiBearerGateway::SatelliteService::discardDuplicate(size_t index)
{
    owner.takeQueuedRecord(index);
    satDuplicate++;
    owner.recordEvent(LOCAL_DROP);
    owner.emitQueueLength();
}

void MarineMultiBearerGateway::SatelliteService::submit(const QueuedRecord& record, uint8_t readyMask)
{
    for (auto it = satHistory.begin(); it != satHistory.end();) {
        if (it->second <= simTime())
            it = satHistory.erase(it);
        else
            ++it;
    }
    const auto bytes = staticPtrCast<const BytesChunk>(record.data);
    satOutstanding = satSocket->sendSegment(destinationId, bytes->getBytes(), *record.deadline);
    satOutstandingTrace = readIdentity(record);
    satHistory.emplace(*satOutstandingTrace, *record.deadline);
    satSubmitted++;
    owner.emitBearerHandoff(record, marineobservation::BearerId::SAT, satOutstanding, readyMask);
    owner.emit(satSubmittedSignal, 1L);
    if (owner.hasListeners(packetSentSignal)) {
        Packet observation("SAT observation", record.data);
        owner.emit(packetSentSignal, &observation);
    }
    owner.emitQueueWait(record);
    owner.emitQueueLength();
}

void MarineMultiBearerGateway::SatelliteService::checkStart() const
{
    if (satRestartBlocked || satBinding != SatBinding::CLOSED)
        throw cRuntimeError("Cannot restart the selector without confirmation that its previous SAT binding closed");
    if (!owner.gate("satSocketIn")->isPathOK() || !owner.gate("satSocketOut")->isPathOK())
        throw cRuntimeError("Connect the selector's SAT socket to a dedicated local SAT service");
}

void MarineMultiBearerGateway::SatelliteService::bind()
{
    satSocket = std::make_unique<VdeSocket>();
    satBinding = SatBinding::BINDING;
    satSocket->setServiceProtocol(vdes::sat::vdeSatProtocol);
    satSocket->setOutputGate(owner.gate("satSocketOut"));
    satSocket->setCallback(this);
    satSocket->bind();
}

void MarineMultiBearerGateway::SatelliteService::closeWhenBound()
{
    if (satBinding == SatBinding::BOUND) {
        satBinding = SatBinding::CLOSING;
        satSocket->close();
    }
}

void MarineMultiBearerGateway::SatelliteService::crash()
{
    if (satOutstanding) {
        auto request = *satOutstanding;
        auto trace = satOutstandingTrace;
        satOutstanding.reset();
        satOutstandingTrace.reset();
        satAborted++;
        owner.recordEvent(DISCARDED_ON_STOP);
        if (trace)
            owner.emitBearerCompletion(marineobservation::BearerId::SAT, trace->first, trace->second, request, -1);
    }
    satRestartBlocked = satRestartBlocked || satBinding != SatBinding::CLOSED;
    if (satSocket)
        satSocket->destroy();
    satBinding = SatBinding::CLOSED;
}

void MarineMultiBearerGateway::SatelliteService::processMessage(cMessage *message, bool up)
{
    if (!up || satBinding == SatBinding::CLOSED || !satSocket->belongsToSocket(message)) {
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

void MarineMultiBearerGateway::SatelliteService::socketBound(VdeServiceResult result)
{
    if (result != VDE_SUCCESS)
        throw cRuntimeError("Selector SAT bind failed with result %d", result);
    satBinding = SatBinding::BOUND;
    if (owner.operationalState == State::STOPPING_OPERATION)
        closeWhenBound();
    else
        owner.rescheduleService();
}

void MarineMultiBearerGateway::SatelliteService::socketClosed()
{
    if (satOutstanding)
        throw cRuntimeError("Selector SAT closed before completing its outstanding request");
    satBinding = SatBinding::CLOSED;
    if (owner.operationalState == State::STOPPING_OPERATION && owner.canFinishStop())
        owner.finishActiveOperation();
}

void MarineMultiBearerGateway::SatelliteService::sendCompleted(uint64_t request, VdeServiceResult result)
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
    owner.emit(satCompletionResultSignal, static_cast<intval_t>(result));
    if (trace)
        owner.emitBearerCompletion(marineobservation::BearerId::SAT, trace->first, trace->second, request, static_cast<int>(result));
    owner.rescheduleService();
}

void MarineMultiBearerGateway::SatelliteService::finish()
{
    owner.recordScalar("satSubmitted", satSubmitted);
    owner.recordScalar("satSuccess", satSuccess);
    owner.recordScalar("satFailure", satFailure);
    owner.recordScalar("satAborted", satAborted);
    owner.recordScalar("satDuplicate", satDuplicate);
    owner.recordScalar("satOutstanding", satOutstanding.has_value());
    owner.recordScalar("satStaleIndication", satStaleIndication);
    for (const auto& [result, count] : satResults)
        owner.recordScalar(("satResult-" + std::to_string(result)).c_str(), count);
    ASSERT(satSubmitted == satSuccess + satFailure + satAborted + satOutstanding.has_value());
}

} // namespace inet
