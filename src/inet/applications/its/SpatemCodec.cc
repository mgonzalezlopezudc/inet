//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <array>

#include "inet/applications/its/ItsFacilitiesCodec.h"
#include "inet/applications/its/SpatemMessage.h"

namespace inet::its {

namespace {

constexpr int millisecondsPerMinute = 60000;
constexpr int millisecondsPerDecisecond = 100;
constexpr int decisecondsPerHour = 36000;
constexpr UperRange minuteOfYearRange{0, 527040};
constexpr UperRange movementCount{1, 255};
constexpr UperRange timeMarkRange{0, 36001};

void validateSpatem(const Spatem& message)
{
    if (message.minuteOfYear >= minuteOfYearRange.maximum || message.millisecondOfMinute >= millisecondsPerMinute)
        throw cRuntimeError("Invalid SPATEM publication time");
    std::array<bool, 256> seen{};
    for (const auto& movement : message.movements) {
        if (movement.group == 0 || seen[movement.group])
            throw cRuntimeError("Invalid or duplicated SPATEM signal group");
        seen[movement.group] = true;
    }
}

} // namespace

void Spatem::setPublicationTime(int64_t elapsedMilliseconds)
{
    if (elapsedMilliseconds < 0 || elapsedMilliseconds / millisecondsPerMinute >= minuteOfYearRange.maximum)
        throw cRuntimeError("SPATEM publication time lies outside the simulated year");
    minuteOfYear = elapsedMilliseconds / millisecondsPerMinute;
    millisecondOfMinute = elapsedMilliseconds % millisecondsPerMinute;
}

int64_t Spatem::getPublicationTime() const
{
    return int64_t(minuteOfYear) * millisecondsPerMinute + millisecondOfMinute;
}

uint16_t Spatem::endTimeMark(int64_t endMilliseconds)
{
    if (endMilliseconds < 0)
        throw cRuntimeError("Invalid SPATEM movement end time");
    return (endMilliseconds / millisecondsPerDecisecond) % decisecondsPerHour;
}

uint16_t Spatem::getEndTimeMark(int64_t endMilliseconds) const
{
    const auto publication = getPublicationTime();
    if (endMilliseconds < publication)
        throw cRuntimeError("SPATEM movement end time precedes publication");
    // TS 103 301 V2.3.1, Annex A, DSRC TimeMark. At one full turn the
    // modulo value would be indistinguishable from the publication tick.
    if (endMilliseconds / millisecondsPerDecisecond - publication / millisecondsPerDecisecond >= decisecondsPerHour)
        return decisecondsPerHour;
    return endTimeMark(endMilliseconds);
}

std::optional<int64_t> Spatem::getMinEndTime(const SignalMovement& movement) const
{
    if (!movement.minEndTime || *movement.minEndTime >= decisecondsPerHour)
        return std::nullopt;
    const auto publication = getPublicationTime() / millisecondsPerDecisecond;
    auto end = publication / decisecondsPerHour * decisecondsPerHour + *movement.minEndTime;
    if (end < publication)
        end += decisecondsPerHour;
    return end * millisecondsPerDecisecond;
}

std::vector<uint8_t> Spatem::encode() const
{
    validateSpatem(*this);
    UperWriter writer;
    encodePduHeader(writer, 4, stationId);
    writer.bits(4, 4); // Root SPAT with minute-of-year present.
    writer.integer(minuteOfYear, minuteOfYearRange);
    writer.bits(0, 5); // One IntersectionState.
    writer.bits(8, 7); // Root IntersectionState with DSecond present.
    intersection.encode(writer);
    writer.integer(geometryRevision, {0, 127});
    writer.bits(status, 16);
    writer.bits(millisecondOfMinute, 16);
    writer.integer(movements.size(), movementCount);
    for (const auto& movement : movements) {
        writer.bits(0, 4); // MovementState extension and three optionals absent.
        writer.bits(movement.group, 8);
        writer.bits(0, 4); // One MovementEvent.
        writer.bits(movement.minEndTime ? 4 : 0, 4);
        writer.integer(static_cast<uint8_t>(movement.phase), {0, 9});
        if (movement.minEndTime) {
            writer.bits(0, 5); // TimeChangeDetails with minEndTime only.
            writer.integer(*movement.minEndTime, timeMarkRange);
        }
    }
    return writer.bytes();
}

Spatem Spatem::decode(const std::vector<uint8_t>& bytes)
{
    UperReader reader(bytes);
    Spatem result;
    result.stationId = decodePduHeader(reader, 4);
    reader.expect(4, 4);
    result.minuteOfYear = reader.integer(minuteOfYearRange);
    reader.expect(0, 5);
    reader.expect(8, 7);
    result.intersection = IntersectionReference::decode(reader);
    result.geometryRevision = reader.integer({0, 127});
    result.status = reader.bits(16);
    result.millisecondOfMinute = reader.bits(16);
    const auto count = reader.integer(movementCount);
    for (auto i = 0; i < count; ++i) {
        SignalMovement movement;
        reader.expect(0, 4);
        movement.group = reader.bits(8);
        reader.expect(0, 4);
        const auto flags = reader.bits(4);
        if (flags != 0 && flags != 4)
            throw cRuntimeError("Unsupported SPATEM movement fields");
        movement.phase = static_cast<MovementPhase>(reader.integer({0, 9}));
        if (flags != 0) {
            reader.expect(0, 5);
            movement.minEndTime = reader.integer(timeMarkRange);
        }
        result.movements.push_back(movement);
    }
    reader.finish();
    validateSpatem(result);
    return result;
}

} // namespace inet::its
