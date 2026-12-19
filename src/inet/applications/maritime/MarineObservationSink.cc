// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/maritime/MarineObservationSink.h"

#include "inet/applications/maritime/MarineNumericReading.h"
#include "inet/applications/maritime/MarineObservationAck.h"
#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/common/ModuleAccess.h"
#include "inet/common/Simsignals.h"
#include "inet/networklayer/common/L3AddressResolver.h"
#include "inet/networklayer/common/L3AddressTag_m.h"
#include "inet/transportlayer/common/L4PortTag_m.h"

namespace inet {

Define_Module(MarineObservationSink);

static simsignal_t uniqueSignal = cComponent::registerSignal("unique");
static simsignal_t duplicatesSignal = cComponent::registerSignal("duplicates");
static simsignal_t conflictsSignal = cComponent::registerSignal("conflicts");
static simsignal_t malformedSignal = cComponent::registerSignal("malformed");
static simsignal_t uniquePayloadBytesSignal = cComponent::registerSignal("uniquePayloadBytes");
static simsignal_t observationDelaySignal = cComponent::registerSignal("observationDelay");
static simsignal_t batchItemReceivedSignal = cComponent::registerSignal("batchItemReceived");

void MarineObservationSink::initialize(int stage)
{
    ApplicationBase::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        auto limit = par("maxPayloadBytes").intValue();
        if (limit < 0 || limit > MarineObservationCodec::MAX_IPV4_PAYLOAD_BYTES)
            throw cRuntimeError("Invalid maxPayloadBytes");
        maxPayloadBytes = limit;
        numericPayload = par("numericPayload").boolValue();
        if (numericPayload && maxPayloadBytes < MarineNumericReading::BYTES)
            throw cRuntimeError("Numeric observations require a payload limit of at least 18 bytes");
        auto itemLimit = par("maxBatchItems").intValue();
        if (itemLimit < 0 || itemLimit > std::numeric_limits<uint16_t>::max() || (itemLimit > 0 && numericPayload))
            throw cRuntimeError("Configure a valid batch limit on a separate observation port");
        maxBatchItems = itemLimit;
        if (maxBatchItems > 0) {
            auto outerLimit = par("maxOuterRecords").intValue();
            auto historyLimit = par("maxBatchItemHistory").intValue();
            maxItemAge = par("maxItemAge");
            if (outerLimit <= 0 || historyLimit <= 0 || maxItemAge <= SIMTIME_ZERO ||
                maxPayloadBytes < MarineObservationBatch::PREFIX_BYTES + MarineObservationBatch::ITEM_BYTES)
                throw cRuntimeError("Invalid batch history limits, age limit or payload cap");
            maxOuterRecords = outerLimit;
            maxBatchItemHistory = historyLimit;
        }
    }
}

void MarineObservationSink::handleStartOperation(LifecycleOperation *)
{
    const char *address = par("localAddress");
    auto port = par("localPort").intValue();
    auto localAddress = *address ? L3AddressResolver().resolve(address) : L3Address();
    if ((*address && (localAddress.getType() != L3Address::IPv4 || localAddress.isUnspecified())) ||
        port <= 0 || port > 65535)
        throw cRuntimeError("Invalid observation sink IPv4 socket binding");
    socket.setOutputGate(gate("socketOut"));
    socket.setCallback(this);
    socket.bind(localAddress, port);
    accepting = true;
}

void MarineObservationSink::handleMessageWhenUp(cMessage *message)
{
    socket.processMessage(message);
}

void MarineObservationSink::handleStopOperation(LifecycleOperation *)
{
    accepting = false;
    socket.close();
    delayActiveOperationFinish(par("stopOperationTimeout"));
}

void MarineObservationSink::handleCrashOperation(LifecycleOperation *operation)
{
    accepting = false;
    if (operation->getRootModule() != getContainingNode(this))
        socket.destroy();
}

void MarineObservationSink::socketDataArrived(UdpSocket *, Packet *packet)
{
    acceptObservation(packet);
}

void MarineObservationSink::acceptObservation(Packet *packet)
{
    std::unique_ptr<Packet> owned(packet);
    if (!accepting)
        return;
    simtime_t creationTime;
    auto header = MarineObservationCodec::readHeader(*packet, maxPayloadBytes, simTime(), creationTime);
    Ptr<const BytesChunk> bytes;
    if (header != nullptr) {
        try {
            bytes = packet->peekDataAsBytes();
        }
        catch (const cRuntimeError&) {
            // The data could not be represented as an observation wire record.
        }
    }
    if (bytes == nullptr ||
        (numericPayload && !MarineNumericReading::isValid(bytes->getBytes().data() + MarineObservationCodec::HEADER_BYTES,
                                                         header->getPayloadLength()))) {
        malformed++;
        if (maxBatchItems > 0)
            rejectedBatches++;
        emit(malformedSignal, 1L);
        return;
    }

    std::vector<MarineObservationBatch::Item> acceptedItems;
    if (maxBatchItems > 0 && !acceptBatch(*header, bytes, creationTime, acceptedItems))
        return;
    received++;
    auto identity = std::make_pair(header->getSourceId(), header->getSequence());
    auto [first, inserted] = firstRecords.try_emplace(identity, bytes);
    if (inserted) {
        unique++;
        auto payloadBytes = header->getPayloadLength();
        uniquePayloadBytes += payloadBytes;
        emit(uniqueSignal, 1L);
        emit(uniquePayloadBytesSignal, static_cast<intval_t>(payloadBytes));
        emit(observationDelaySignal, simTime() - creationTime);
    }
    else {
        duplicates++;
        bool conflict = bytes->getBytes() != first->second->getBytes();
        if (conflict)
            conflicts++;
        emit(duplicatesSignal, 1L);
        if (conflict)
            emit(conflictsSignal, 1L);
    }
    if (par("acknowledgeObservations").boolValue() && (inserted || bytes->getBytes() == first->second->getBytes())) {
        auto address = packet->findTag<L3AddressInd>();
        auto port = packet->findTag<L4PortInd>();
        if (address && port && socket.isOpen() && port->getSrcPort() > 0) {
            auto ack = new Packet("observationAck", makeShared<BytesChunk>(marineobservation::acknowledgment(*bytes)));
            socket.sendTo(ack, address->getSrcAddress(), port->getSrcPort());
        }
    }
    emit(packetReceivedSignal, packet);
    for (const auto& item : acceptedItems)
        emitBatchItem(header->getSourceId(), item);
}

void MarineObservationSink::expireBatchHistory(simtime_t now)
{
    for (auto it = batchExpiry.begin(); it != batchExpiry.end();) {
        if (it->second <= now) {
            firstRecords.erase(it->first);
            it = batchExpiry.erase(it);
        }
        else
            ++it;
    }
    for (auto it = batchItems.begin(); it != batchItems.end();) {
        if (it->second.expiry <= now)
            it = batchItems.erase(it);
        else
            ++it;
    }
}

bool MarineObservationSink::acceptBatch(const MarineObservationHeader& header, const Ptr<const BytesChunk>& bytes,
                                       simtime_t creationTime, std::vector<MarineObservationBatch::Item>& acceptedItems)
{
    auto reject = [&]() {
        rejectedBatches++;
        return false;
    };
    auto conflict = [&]() {
        conflicts++;
        emit(conflictsSignal, 1L);
        return reject();
    };
    auto items = MarineObservationBatch::decode(bytes->getBytes().data() + MarineObservationCodec::HEADER_BYTES,
                                               header.getPayloadLength(), header.getCreationTimeNs(),
                                               maxBatchItems, maxPayloadBytes);
    if (!items) {
        malformed++;
        emit(malformedSignal, 1L);
        return reject();
    }
    simtime_t now = simTime();
    expireBatchHistory(now);
    Identity identity{header.getSourceId(), header.getSequence()};
    auto retained = firstRecords.find(identity);
    if (retained != firstRecords.end())
        return retained->second->getBytes() == bytes->getBytes() || conflict();
    if (firstRecords.size() == maxOuterRecords || maxItemAge > SimTime::getMaxTime() - creationTime)
        return reject();

    std::vector<RetainedItem> newItems;
    for (const auto& item : *items) {
        simtime_t generated = *MarineObservationCodec::decodeTimestamp(item.generationNs);
        if (now - generated >= maxItemAge || maxItemAge > SimTime::getMaxTime() - generated)
            return reject();
        auto previous = batchItems.find({header.getSourceId(), item.sampleSequence});
        if (previous == batchItems.end())
            newItems.push_back({item, generated + maxItemAge});
        else if (previous->second.item.generationNs != item.generationNs || previous->second.item.reading != item.reading)
            return conflict();
    }
    if (newItems.size() > maxBatchItemHistory - batchItems.size())
        return reject();

    batchExpiry.emplace(identity, creationTime + maxItemAge);
    for (const auto& entry : newItems)
        batchItems.emplace(Identity{header.getSourceId(), entry.item.sampleSequence}, entry);
    uniqueBatchItems += newItems.size();
    duplicateBatchItems += items->size() - newItems.size();
    for (const auto& entry : newItems)
        acceptedItems.push_back(entry.item);
    return true;
}

void MarineObservationSink::emitBatchItem(uint32_t sourceId, const MarineObservationBatch::Item& item)
{
    auto header = makeShared<MarineObservationHeader>();
    header->setSourceId(sourceId);
    header->setSequence(item.sampleSequence);
    header->setCreationTimeNs(item.generationNs);
    header->setPayloadLength(item.reading.size());
    Packet packet("observation batch item", header);
    packet.insertAtBack(makeShared<BytesChunk>(std::vector<uint8_t>(item.reading.begin(), item.reading.end())));
    emit(batchItemReceivedSignal, &packet);
}

void MarineObservationSink::socketErrorArrived(UdpSocket *, Indication *indication)
{
    delete indication;
}

void MarineObservationSink::socketClosed(UdpSocket *)
{
    if (operationalState == State::STOPPING_OPERATION)
        finishActiveOperation();
}

void MarineObservationSink::finish()
{
    ApplicationBase::finish();
    recordScalar("received", received);
    recordScalar("unique", unique);
    recordScalar("duplicates", duplicates);
    recordScalar("conflicts", conflicts);
    recordScalar("malformed", malformed);
    recordScalar("uniquePayloadBytes", uniquePayloadBytes);
    ASSERT(received == unique + duplicates);
    if (maxBatchItems > 0) {
        recordScalar("uniqueBatchItems", uniqueBatchItems);
        recordScalar("duplicateBatchItems", duplicateBatchItems);
        recordScalar("rejectedBatches", rejectedBatches);
    }
}

} // namespace inet
