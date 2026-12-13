// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/applications/maritime/MarineObservationCodec.h"
#include "inet/applications/maritime/MarineObservationSink.h"
#include "inet/applications/maritime/MarineObservationSource.h"
#include "inet/common/checksum/Checksum.h"

namespace inet {

namespace {

constexpr int HEADER_BYTES = 24;
constexpr int SEGMENT_BYTES = 170;
constexpr int MAX_OBJECT_BYTES = 65536;
constexpr int MAX_ACTIVE = 4;
constexpr int MAX_IDENTITIES = 16;
constexpr int MAX_RESERVED_BYTES = MAX_ACTIVE * MAX_OBJECT_BYTES;
constexpr uint32_t VERSION = 0x01000000;

const simsignal_t objectReceivedSignal = cComponent::registerSignal("objectReceived");

size_t numberOfSegments(size_t size)
{
    return (size + SEGMENT_BYTES - 1) / SEGMENT_BYTES;
}

void appendUnsigned(std::vector<uint8_t>& bytes, uint64_t value, int width)
{
    for (int i = width - 1; i >= 0; i--)
        bytes.push_back(static_cast<uint8_t>(value >> (i * 8)));
}

uint64_t readUnsigned(const std::vector<uint8_t>& bytes, size_t offset, size_t width)
{
    uint64_t value = 0;
    for (size_t i = 0; i < width; i++)
        value = (value << 8) | bytes[offset + i];
    return value;
}

} // namespace

/**
 * @ingroup maritime_observations
 *
 * Splits one object into paced observation records for transport over the observation service.
 */
class MarineBulkObservationSource : public MarineObservationSource
{
    std::string object;
    uint64_t objectId = 0;
    uint32_t checksum = 0;
    size_t index = 0;
    std::optional<simtime_t> generatedAt;

    virtual void initialize(int stage) override
    {
        MarineObservationSource::initialize(stage);
        if (stage == INITSTAGE_LOCAL) {
            if (selectionConfig.adaptive)
                throw cRuntimeError("Adaptive bearer selection is not supported by the bulk source");
            object = par("objectPayload").stdstringValue();
            auto configuredId = par("objectId").intValue();
            if (object.empty() || object.size() > MAX_OBJECT_BYTES || configuredId < 0)
                throw cRuntimeError("A bulk observation requires 1 to 65536 bytes and a nonnegative objectId");
            objectId = configuredId;
            remaining = numberOfSegments(object.size());
            checksum = crc32_iso_hdlc(reinterpret_cast<const uint8_t *>(object.data()), object.size());
        }
    }

    virtual void handleMessageWhenUp(cMessage *message) override
    {
        if (message != sendTimer) {
            MarineObservationSource::handleMessageWhenUp(message);
            return;
        }
        if (!generatedAt)
            generatedAt = simTime();
        const auto start = index * SEGMENT_BYTES;
        const auto length = std::min<size_t>(SEGMENT_BYTES, object.size() - start);
        std::vector<uint8_t> bytes;
        bytes.reserve(HEADER_BYTES + length);
        appendUnsigned(bytes, VERSION, 4);
        appendUnsigned(bytes, objectId, 8);
        appendUnsigned(bytes, object.size(), 4);
        appendUnsigned(bytes, index++, 2);
        appendUnsigned(bytes, numberOfSegments(object.size()), 2);
        appendUnsigned(bytes, checksum, 4);
        bytes.insert(bytes.end(), object.begin() + start, object.begin() + start + length);
        sendObservation(makeShared<BytesChunk>(std::move(bytes)), *generatedAt);
        if (remaining > 0 && sendInterval <= SimTime::getMaxTime() - simTime())
            scheduleAfter(sendInterval, sendTimer);
    }
};

/**
 * @ingroup maritime_observations
 *
 * Collects segments of a bulk object on a dedicated observation port and tracks reassembly.
 */
class MarineBulkObservationSink : public MarineObservationSink
{
    struct Assembly {
        uint32_t checksum;
        std::vector<uint8_t> bytes;
        std::vector<bool> present;
        size_t received = 0;
    };

    struct Entry {
        simtime_t deadline;
        std::optional<Assembly> assembly;
    };

    simtime_t maximumAge;
    cMessage *expiryTimer = nullptr;
    std::map<Identity, Entry> entries;
    size_t active = 0;
    size_t reserved = 0;
    int64_t completed = 0;
    int64_t completedBytes = 0;
    int64_t conflictingSegments = 0;
    int64_t checksumFailures = 0;
    int64_t expiredObjects = 0;
    int64_t expiredSegments = 0;
    int64_t duplicateSegments = 0;
    int64_t refused = 0;
    int64_t malformedSegments = 0;

    virtual void initialize(int stage) override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    virtual void handleMessageWhenUp(cMessage *message) override;
    virtual void socketDataArrived(UdpSocket *, Packet *packet) override;
    virtual void finish() override;

    void expire();
    void closeAssembly(Entry& entry);
    void acceptSegment(Packet& packet);

  public:
    virtual ~MarineBulkObservationSink() { cancelAndDelete(expiryTimer); }
};

Define_Module(MarineBulkObservationSource);
Define_Module(MarineBulkObservationSink);

void MarineBulkObservationSink::initialize(int stage)
{
    MarineObservationSink::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        maximumAge = marineobservation::readDuration(par("maximumAge"));
        if (maximumAge <= SIMTIME_ZERO)
            throw cRuntimeError("Bulk maximumAge must be positive");
        expiryTimer = new cMessage("expire bulk observations");
    }
}

void MarineBulkObservationSink::handleStartOperation(LifecycleOperation *operation)
{
    MarineObservationSink::handleStartOperation(operation);
    expire();
}

void MarineBulkObservationSink::handleStopOperation(LifecycleOperation *operation)
{
    cancelEvent(expiryTimer);
    MarineObservationSink::handleStopOperation(operation);
}

void MarineBulkObservationSink::handleCrashOperation(LifecycleOperation *operation)
{
    cancelEvent(expiryTimer);
    MarineObservationSink::handleCrashOperation(operation);
}

void MarineBulkObservationSink::handleMessageWhenUp(cMessage *message)
{
    if (message == expiryTimer)
        expire();
    else
        MarineObservationSink::handleMessageWhenUp(message);
}

void MarineBulkObservationSink::socketDataArrived(UdpSocket *, Packet *packet)
{
    const std::unique_ptr<Packet> owned(packet);
    if (accepting) {
        expire();
        acceptSegment(*packet);
        expire();
    }
}

void MarineBulkObservationSink::closeAssembly(Entry& entry)
{
    reserved -= entry.assembly->bytes.size();
    active--;
    entry.assembly.reset();
}

void MarineBulkObservationSink::expire()
{
    std::optional<simtime_t> next;
    for (auto it = entries.begin(); it != entries.end();) {
        if (it->second.deadline <= simTime()) {
            if (it->second.assembly) {
                closeAssembly(it->second);
                expiredObjects++;
            }
            it = entries.erase(it);
        }
        else {
            if (!next || it->second.deadline < *next)
                next = it->second.deadline;
            ++it;
        }
    }
    if (next)
        rescheduleAt(*next, expiryTimer);
    else
        cancelEvent(expiryTimer);
}

void MarineBulkObservationSink::acceptSegment(Packet& packet)
{
    simtime_t created;
    const auto header = MarineObservationCodec::readHeader(packet, HEADER_BYTES + SEGMENT_BYTES, simTime(), created);
    if (!header || header->getPayloadLength() <= HEADER_BYTES || maximumAge > SimTime::getMaxTime() - created) {
        malformedSegments++;
        return;
    }
    Ptr<const BytesChunk> wire;
    try {
        wire = packet.peekDataAsBytes();
    }
    catch (const cRuntimeError&) {
        malformedSegments++;
        return;
    }
    const auto& bytes = wire->getBytes();
    constexpr auto base = MarineObservationCodec::HEADER_BYTES;
    const auto size = readUnsigned(bytes, base + 12, 4);
    const auto index = readUnsigned(bytes, base + 16, 2);
    const auto count = readUnsigned(bytes, base + 18, 2);
    const auto checksum = readUnsigned(bytes, base + 20, 4);
    const auto offset = index * SEGMENT_BYTES;
    const auto length = header->getPayloadLength() - HEADER_BYTES;
    if (readUnsigned(bytes, base, 4) != VERSION || size == 0 || size > MAX_OBJECT_BYTES ||
        count != numberOfSegments(size) || index >= count ||
        static_cast<size_t>(length) != std::min<size_t>(SEGMENT_BYTES, size - offset))
    {
        malformedSegments++;
        return;
    }
    const auto deadline = created + maximumAge;
    if (simTime() >= deadline) {
        expiredSegments++;
        return;
    }
    const Identity key{header->getSourceId(), readUnsigned(bytes, base + 4, 8)};
    auto it = entries.find(key);
    if (it == entries.end()) {
        if (entries.size() >= MAX_IDENTITIES || active >= MAX_ACTIVE || size > MAX_RESERVED_BYTES - reserved) {
            refused++;
            return;
        }
        Assembly assembly{static_cast<uint32_t>(checksum), std::vector<uint8_t>(size), std::vector<bool>(count)};
        it = entries.emplace(key, Entry{deadline, std::move(assembly)}).first;
        reserved += size;
        active++;
    }
    auto& entry = it->second;
    if (!entry.assembly) {
        duplicateSegments++;
        return;
    }
    auto& assembly = *entry.assembly;
    const auto begin = bytes.begin() + base + HEADER_BYTES;
    const auto end = bytes.end();
    const bool present = index < assembly.present.size() && assembly.present[index];
    if (entry.deadline != deadline || assembly.bytes.size() != size || assembly.checksum != checksum ||
        (present && !std::equal(begin, end, assembly.bytes.begin() + offset)))
    {
        closeAssembly(entry);
        conflictingSegments++;
        return;
    }
    if (present) {
        duplicateSegments++;
        return;
    }
    std::copy(begin, end, assembly.bytes.begin() + offset);
    assembly.present[index] = true;
    if (++assembly.received == count) {
        if (crc32_iso_hdlc(assembly.bytes) == assembly.checksum) {
            completed++;
            completedBytes += size;
            Packet object("bulk observation", makeShared<BytesChunk>(assembly.bytes));
            closeAssembly(entry);
            emit(objectReceivedSignal, &object);
        }
        else {
            closeAssembly(entry);
            checksumFailures++;
        }
    }
}

void MarineBulkObservationSink::finish()
{
    ApplicationBase::finish();
    recordScalar("completedObjects", completed);
    recordScalar("completedObjectBytes", completedBytes);
    recordScalar("conflictingSegments", conflictingSegments);
    recordScalar("checksumFailures", checksumFailures);
    recordScalar("expiredObjects", expiredObjects);
    recordScalar("expiredSegments", expiredSegments);
    recordScalar("duplicateSegments", duplicateSegments);
    recordScalar("refusedSegments", refused);
    recordScalar("malformedSegments", malformedSegments);
    recordScalar("reservedBytes", reserved);
}

} // namespace inet
