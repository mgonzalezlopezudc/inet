// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/maritime/MarineObservationSource.h"

#include <charconv>
#include <fstream>
#include <limits>
#include <string_view>

#include "inet/applications/maritime/MarineNumericReading.h"
#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/applications/maritime/MarineObservationTiming.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/Simsignals.h"
#include "inet/linklayer/common/InterfaceTag_m.h"
#include "inet/networklayer/common/FragmentationTag_m.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/networklayer/common/NetworkInterface.h"

namespace inet {

Define_Module(MarineObservationSource);

static simsignal_t generatedSignal = cComponent::registerSignal("generated");
static simsignal_t observationRefusedSignal = cComponent::registerSignal("observationRefused");
static constexpr short BATCH_PRIORITY = 1;
static constexpr short SAMPLE_PRIORITY = 2;

MarineObservationSource::~MarineObservationSource()
{
    cancelAndDelete(sendTimer);
    cancelAndDelete(batchTimer);
}

void MarineObservationSource::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        selectionConfig = marineobservation::readBearerSelectionConfig(this);
        if (par("replicateOnAcoustic").boolValue() &&
            (selectionConfig.adaptive || par("opticalInterface").stdstringValue().empty()))
            throw cRuntimeError("Acoustic replication requires legacy dual-interface selection");
        adaptiveRecordAge = selectionConfig.adaptive ? marineobservation::readDuration(par("adaptiveRecordAge")) : SIMTIME_ZERO;
        if (selectionConfig.adaptive && adaptiveRecordAge < SIMTIME_ZERO)
            throw cRuntimeError("Invalid adaptive record age");
        if (selectionConfig.adaptive && (par("opticalInterface").stdstringValue().empty() ||
                par("acousticInterface").stdstringValue().empty()))
            throw cRuntimeError("Adaptive source selection requires both interfaces");
        bearerEstimates = {
            marineobservation::readBearerEstimate(this, "acoustic", marineobservation::BearerId::ACOUSTIC, selectionConfig.adaptive),
            marineobservation::readBearerEstimate(this, "optical", marineobservation::BearerId::OPTICAL, selectionConfig.adaptive)
        };
        auto configuredSourceId = par("sourceId").intValue();
        if (configuredSourceId <= 0 || configuredSourceId > std::numeric_limits<uint32_t>::max())
            throw cRuntimeError("sourceId must be a nonzero 32-bit unsigned integer");
        sourceId = configuredSourceId;
        auto lengthLimit = par("maxPayloadBytes").intValue();
        auto bytes = par("payload").stdstringValue();
        if (lengthLimit < 0 || lengthLimit > MarineObservationCodec::MAX_IPV4_PAYLOAD_BYTES ||
            bytes.size() > static_cast<uint64_t>(lengthLimit))
            throw cRuntimeError("Observation payload exceeds the configured IPv4 payload budget");
        if (!bytes.empty())
            payload = makeShared<BytesChunk>(std::vector<uint8_t>(bytes.begin(), bytes.end()));
        startTime = par("startTime");
        sendInterval = par("sendInterval");
        remaining = par("recordCount").intValue();
        if (startTime < SIMTIME_ZERO || sendInterval <= SIMTIME_ZERO || remaining < 0)
            throw cRuntimeError("Invalid observation start time, send interval or record count");
        sendTimer = new cMessage("send observation");
        traceWorkload = !par("sampleTrace").stdstringValue().empty();
        auto itemLimit = par("maxBatchItems").intValue();
        if (itemLimit < 0 || itemLimit > std::numeric_limits<uint16_t>::max() || (itemLimit > 0 && !traceWorkload))
            throw cRuntimeError("Batching requires a numeric trace and a valid item limit");
        maxBatchItems = itemLimit;
        if (traceWorkload) {
            auto maxRows = par("maxSampleRows").intValue();
            reportEverySample = par("reportEverySample").boolValue();
            threshold = par("changeThreshold").doubleValue();
            maxSilence = par("maxSilence");
            if (maxRows <= 0 || !std::isfinite(threshold) || threshold <= 0 ||
                maxSilence == SIMTIME_ZERO || !bytes.empty() || lengthLimit < MarineNumericReading::BYTES)
                throw cRuntimeError("Invalid numeric observation trace configuration");
            loadSampleTrace(resolveResourcePath(par("sampleTrace")), maxRows);
            sendTimer->setSchedulingPriority(SAMPLE_PRIORITY);
            if (maxBatchItems > 0) {
                maxBatchBytes = lengthLimit;
                try {
                    maxBatchWait = marineobservation::parseAvailabilityTime(par("maxBatchWait").stdstringValue());
                }
                catch (const cRuntimeError&) {
                    throw cRuntimeError("maxBatchWait must be a decimal duration exactly representable at the simulation time resolution");
                }
                if (maxBatchWait <= SIMTIME_ZERO || !MarineObservationCodec::encodeTimestamp(maxBatchWait) ||
                    maxBatchBytes < MarineObservationBatch::PREFIX_BYTES + MarineObservationBatch::ITEM_BYTES)
                    throw cRuntimeError("Batching requires a positive whole-nanosecond wait and room for one item");
                for (const auto& sample : samples) {
                    if (maxBatchWait > SimTime::getMaxTime() - sample.time ||
                        !MarineObservationCodec::encodeTimestamp(sample.time + maxBatchWait))
                        throw cRuntimeError("A batch timer would exceed the observation timestamp range");
                }
                batchTimer = new cMessage("flush observation batch");
                batchTimer->setSchedulingPriority(BATCH_PRIORITY);
            }
        }
    }
}

void MarineObservationSource::loadSampleTrace(const std::string& path, size_t maxRows)
{
    std::ifstream input(path);
    std::string row;
    auto readRow = [&]() {
        if (!std::getline(input, row))
            return false;
        if (!row.empty() && row.back() == '\r')
            row.pop_back();
        return true;
    };
    if (!readRow() || row != "timeNs,valueC")
        throw cRuntimeError("Observation trace '%s' must start with timeNs,valueC", path.c_str());
    while (readRow()) {
        size_t line = samples.size() + 2;
        if (samples.size() == maxRows)
            throw cRuntimeError("Observation trace '%s' exceeds maxSampleRows", path.c_str());
        auto comma = row.find(',');
        if (comma == std::string::npos)
            throw cRuntimeError("Missing observation trace separator at line %zu", line);
        auto begin = row.data();
        auto end = begin + row.size();
        uint64_t timestamp;
        double value;
        auto timeResult = std::from_chars(begin, begin + comma, timestamp);
        auto valueStart = begin + comma + 1;
        if (valueStart != end && *valueStart == '+') {
            ++valueStart;
            if (valueStart != end && *valueStart == '-')
                throw cRuntimeError("Invalid observation trace value at line %zu", line);
        }
        auto valueResult = std::from_chars(valueStart, end, value);
        if (timeResult.ec != std::errc{} || timeResult.ptr != begin + comma ||
            valueResult.ec != std::errc{} || valueResult.ptr != end || !std::isfinite(value))
            throw cRuntimeError("Invalid observation trace row at line %zu", line);
        auto time = MarineObservationCodec::decodeTimestamp(timestamp);
        if (!time || (!samples.empty() && *time <= samples.back().time))
            throw cRuntimeError("Observation trace timestamps must be representable and increasing at line %zu", line);
        samples.push_back({*time, value == 0 ? 0 : value});
    }
    if (!input.eof() || samples.empty())
        throw cRuntimeError("Failed to read observation trace '%s' or no samples were found", path.c_str());
}

void MarineObservationSource::scheduleNextSample()
{
    while (sampleCursor < samples.size() && samples[sampleCursor].time < simTime()) {
        ++sampleCursor;
        ++missed;
    }
    if (sampleCursor < samples.size())
        scheduleAt(samples[sampleCursor].time, sendTimer);
}

void MarineObservationSource::processSample()
{
    const auto& sample = samples.at(sampleCursor++);
    ASSERT(sample.time == simTime());
    uint64_t sampleSequence = sampled++;
    bool newExtreme = sampleSequence == 0 || sample.value < minimumSample || sample.value > maximumSample;
    minimumSample = sampleSequence == 0 ? sample.value : std::min(minimumSample, sample.value);
    maximumSample = sampleSequence == 0 ? sample.value : std::max(maximumSample, sample.value);
    bool selected = reportEverySample || !hasReference ||
                    (par("preserveExtrema").boolValue() && newExtreme) ||
                    std::abs(sample.value - lastGeneratedValue) >= threshold ||
                    (maxSilence > SIMTIME_ZERO && sample.time - lastGeneratedTime >= maxSilence);
    if (maxBatchItems > 0) {
        if (selected)
            appendBatchSample(sampleSequence, sample);
        else
            ++suppressed;
    }
    else if (remaining == 0)
        ++suppressedByCap;
    else if (!selected)
        ++suppressed;
    else {
        hasReference = true;
        lastGeneratedValue = sample.value;
        lastGeneratedTime = sample.time;
        sendObservation(MarineNumericReading::encode(sampleSequence, sample.value));
    }
    scheduleNextSample();
}

void MarineObservationSource::appendBatchSample(uint64_t sampleSequence, const Sample& sample)
{
    auto encodedLength = [](size_t count) {
        return MarineObservationBatch::PREFIX_BYTES + count * MarineObservationBatch::ITEM_BYTES;
    };
    if (!pendingBatch.empty() && encodedLength(pendingBatch.size() + 1) > maxBatchBytes)
        flushBatch();
    if (remaining == 0) {
        ++suppressedByCap;
        return;
    }
    if (pendingBatch.empty())
        scheduleAt(sample.time + maxBatchWait, batchTimer);
    auto reading = MarineNumericReading::encode(sampleSequence, sample.value);
    auto timestamp = MarineObservationCodec::encodeTimestamp(sample.time);
    ASSERT(timestamp.has_value());
    MarineObservationBatch::Item item{sampleSequence, *timestamp, {}};
    std::copy(reading->getBytes().begin(), reading->getBytes().end(), item.reading.begin());
    pendingBatch.push_back(item);
    hasReference = true;
    lastGeneratedValue = sample.value;
    lastGeneratedTime = sample.time;
    if (pendingBatch.size() == maxBatchItems || encodedLength(pendingBatch.size()) == maxBatchBytes)
        flushBatch();
}

void MarineObservationSource::flushBatch()
{
    ASSERT(!pendingBatch.empty() && remaining > 0);
    cancelEvent(batchTimer);
    auto timestamp = MarineObservationCodec::encodeTimestamp(simTime());
    ASSERT(timestamp.has_value());
    auto bytes = MarineObservationBatch::encode(pendingBatch, *timestamp, maxBatchItems, maxBatchBytes);
    if (!bytes)
        throw cRuntimeError("Internal observation batch encoding error");
    auto oldest = MarineObservationCodec::decodeTimestamp(pendingBatch.front().generationNs);
    ASSERT(oldest.has_value());
    pendingBatch.clear();
    sendObservation(makeShared<BytesChunk>(std::move(*bytes)), simTime(), *oldest);
}

void MarineObservationSource::discardBatch()
{
    if (batchTimer)
        cancelEvent(batchTimer);
    discardedBatchItems += pendingBatch.size();
    pendingBatch.clear();
}

void MarineObservationSource::handleStartOperation(LifecycleOperation *)
{
    previousBearer.reset();
    auto address = L3AddressResolver().resolve(par("localAddress"));
    destination = L3AddressResolver().resolve(par("destAddress"));
    auto localPort = par("localPort").intValue();
    auto remotePort = par("destPort").intValue();
    if (address.getType() != L3Address::IPv4 || address.isUnspecified() ||
        destination.getType() != L3Address::IPv4 || destination.isUnspecified() ||
        localPort <= 0 || localPort > 65535 || remotePort <= 0 || remotePort > 65535)
        throw cRuntimeError("Invalid observation source IPv4 socket bindings");
    destinationPort = remotePort;
    socket.setOutputGate(gate("socketOut"));
    socket.setCallback(this);
    configureBearers(address);
    if (bearerInterfaces)
        socket.bind(localPort);
    else
        socket.bind(address, localPort);
    if (traceWorkload)
        scheduleNextSample();
    else if (remaining > 0)
        scheduleAt(std::max(startTime, simTime()), sendTimer);
}

void MarineObservationSource::configureBearers(const L3Address& acousticSource)
{
    const auto opticalName = par("opticalInterface").stdstringValue();
    const auto acousticName = par("acousticInterface").stdstringValue();
    const auto opticalDestination = par("opticalDestAddress").stdstringValue();
    const auto opticalWindows = par("opticalAvailability").stdstringValue();
    if (opticalName.empty() && acousticName.empty() && opticalDestination.empty() && opticalWindows.empty())
        return;
    if (opticalName.empty() || acousticName.empty() || acousticName == opticalName || opticalDestination.empty())
        throw cRuntimeError("Configure distinct acoustic and optical interfaces and the optical IPv4 destination");
    opticalAvailability = marineobservation::readAvailability(opticalWindows.c_str());
    if (opticalAvailability.empty())
        throw cRuntimeError("Configure at least one optical availability interval");

    bearerInterfaces = L3AddressResolver().interfaceTableOf(getContainingNode(this));
    auto acoustic = bearerInterfaces->findInterfaceByName(acousticName.c_str());
    auto optical = bearerInterfaces->findInterfaceByName(opticalName.c_str());
    auto opticalAddress = L3AddressResolver().resolve(opticalDestination.c_str());
    if (!acoustic || acoustic->getIpv4Address() != acousticSource.toIpv4() ||
        !optical || optical->getIpv4Address().isUnspecified() ||
        opticalAddress.getType() != L3Address::IPv4 || opticalAddress.isUnspecified())
        throw cRuntimeError("Both observation bearers need IPv4 addresses and the acoustic interface must own localAddress");
    acousticBearer = {acoustic->getInterfaceId(), destination};
    opticalBearer = {optical->getInterfaceId(), opticalAddress};
}

bool MarineObservationSource::isEligible(const Bearer& bearer, int datagramBytes) const
{
    const auto interface = bearerInterfaces->findInterfaceById(bearer.interfaceId);
    return interface && interface->isUp() && interface->hasCarrier() &&
           !interface->getIpv4Address().isUnspecified() &&
           (interface->getMtu() == 0 || datagramBytes <= interface->getMtu());
}

const MarineObservationSource::Bearer *MarineObservationSource::chooseBearer(int datagramBytes, simtime_t policyTime) const
{
    if (selectionConfig.adaptive && (!socket.isOpen() || !gate("socketOut")->isPathOK()))
        return nullptr;
    bool opticalReady = marineobservation::getNextServiceTime(simTime(), simTime(), opticalAvailability) == simTime() &&
            isEligible(opticalBearer, datagramBytes) && par("opticalLinkReady").boolValue();
    bool acousticReady = isEligible(acousticBearer, datagramBytes);
    if (selectionConfig.adaptive) {
        std::optional<simtime_t> deadline;
        if (adaptiveRecordAge > SIMTIME_ZERO) {
            if (adaptiveRecordAge > SimTime::getMaxTime() - policyTime)
                return nullptr;
            deadline = policyTime + adaptiveRecordAge;
            if (*deadline <= simTime())
                return nullptr;
        }
        auto estimates = bearerEstimates;
        estimates[0].ready = acousticReady;
        estimates[1].ready = opticalReady;
        auto chosen = marineobservation::selectBearer(estimates, simTime(), deadline, selectionConfig.metric,
                selectionConfig.energyFloor, selectionConfig.margin, previousBearer);
        return !chosen ? nullptr : *chosen == marineobservation::BearerId::OPTICAL ? &opticalBearer : &acousticBearer;
    }
    if (opticalReady)
        return &opticalBearer;
    return acousticReady ? &acousticBearer : nullptr;
}

void MarineObservationSource::handleMessageWhenUp(cMessage *message)
{
    if (message == batchTimer) {
        flushBatch();
        return;
    }
    if (message != sendTimer) {
        socket.processMessage(message);
        return;
    }
    if (traceWorkload)
        processSample();
    else {
        sendObservation(payload);
        if (remaining > 0 && sendInterval <= SimTime::getMaxTime() - simTime())
            scheduleAfter(sendInterval, sendTimer);
    }
}

void MarineObservationSource::sendObservation(const Ptr<const BytesChunk>& observationPayload)
{
    sendObservation(observationPayload, simTime());
}

void MarineObservationSource::sendObservation(const Ptr<const BytesChunk>& observationPayload, simtime_t generatedAt)
{
    sendObservation(observationPayload, generatedAt, generatedAt);
}

void MarineObservationSource::sendObservation(const Ptr<const BytesChunk>& observationPayload, simtime_t generatedAt, simtime_t policyTime)
{
    auto creationTime = MarineObservationCodec::encodeTimestamp(generatedAt);
    if (!creationTime || nextSequence == std::numeric_limits<uint64_t>::max())
        throw cRuntimeError("Observation creation time or next sequence is outside the wire format");
    auto header = makeShared<MarineObservationHeader>();
    header->setSourceId(sourceId);
    header->setSequence(nextSequence++);
    header->setCreationTimeNs(*creationTime);
    header->setPayloadLength(observationPayload ? observationPayload->getChunkLength().get<B>() : 0);
    auto packet = std::make_unique<Packet>("observation", header);
    if (observationPayload)
        packet->insertAtBack(observationPayload);
    packet->addTag<FragmentationReq>()->setDontFragment(true);
    if (!bearerInterfaces) {
        emit(packetSentSignal, packet.get());
        socket.sendTo(packet.release(), destination, destinationPort);
    }
    else if (const auto bearer = chooseBearer(20 + 8 + packet->getByteLength(), policyTime)) {
        // Duplicate before adding per-interface tags. Both copies retain the same wire identity.
        std::unique_ptr<Packet> copy;
        if (bearer == &opticalBearer && par("replicateOnAcoustic").boolValue() &&
            isEligible(acousticBearer, 28 + packet->getByteLength()))
            copy.reset(packet->dup());
        const auto interface = bearerInterfaces->getInterfaceById(bearer->interfaceId);
        packet->addTag<InterfaceReq>()->setInterfaceId(bearer->interfaceId);
        packet->addTag<L3AddressReq>()->setSrcAddress(interface->getIpv4Address());
        if (selectionConfig.adaptive) {
            std::unique_ptr<Packet> observation(hasListeners(packetSentSignal) ? packet->dup() : nullptr);
            socket.sendTo(packet.release(), bearer->destination, destinationPort);
            previousBearer = bearer == &opticalBearer ? marineobservation::BearerId::OPTICAL : marineobservation::BearerId::ACOUSTIC;
            if (observation)
                emit(packetSentSignal, observation.get());
        }
        else {
            emit(packetSentSignal, packet.get());
            socket.sendTo(packet.release(), bearer->destination, destinationPort);
            if (copy) {
                auto acoustic = bearerInterfaces->getInterfaceById(acousticBearer.interfaceId);
                copy->addTag<InterfaceReq>()->setInterfaceId(acousticBearer.interfaceId);
                copy->addTag<L3AddressReq>()->setSrcAddress(acoustic->getIpv4Address());
                socket.sendTo(copy.release(), acousticBearer.destination, destinationPort);
                acousticCopies++;
            }
        }
    }
    else {
        refused++;
        emit(observationRefusedSignal, packet.get());
    }
    emit(generatedSignal, 1L);
    remaining--;
}

void MarineObservationSource::handleStopOperation(LifecycleOperation *)
{
    cancelEvent(sendTimer);
    discardBatch();
    socket.close();
    delayActiveOperationFinish(par("stopOperationTimeout"));
}

void MarineObservationSource::handleCrashOperation(LifecycleOperation *operation)
{
    cancelEvent(sendTimer);
    discardBatch();
    if (operation->getRootModule() != getContainingNode(this))
        socket.destroy();
}

void MarineObservationSource::socketDataArrived(UdpSocket *, Packet *packet)
{
    delete packet;
}

void MarineObservationSource::socketErrorArrived(UdpSocket *, Indication *indication)
{
    delete indication;
}

void MarineObservationSource::socketClosed(UdpSocket *)
{
    if (operationalState == State::STOPPING_OPERATION)
        finishActiveOperation();
}

void MarineObservationSource::finish()
{
    ApplicationBase::finish();
    recordScalar("generated", nextSequence);
    if (par("replicateOnAcoustic").boolValue())
        recordScalar("acousticCopies", acousticCopies);
    if (bearerInterfaces)
        recordScalar("refused", refused);
    if (traceWorkload) {
        recordScalar("sampled", sampled);
        recordScalar("missedSamples", missed);
        recordScalar("suppressed", suppressed);
        recordScalar("suppressedByCap", suppressedByCap);
    }
    if (batchTimer) {
        recordScalar("discardedBatchItems", discardedBatchItems);
        recordScalar("pendingBatchItems", pendingBatch.size());
    }
}

} // namespace inet
