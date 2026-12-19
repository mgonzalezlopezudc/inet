//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/its/ItsFacilitiesCodec.h"
#include "inet/applications/its/ItsFacilitiesConstraints.h"

namespace inet::its {

using namespace constraints;

namespace {

constexpr int denmMessageId = 1;
constexpr int stationaryVehicle = 94;
constexpr int dangerousSituation = 99;
// ETSI ITS CDD V2.4.1, CauseCodeChoice. Both alternatives use INTEGER (0..255).
constexpr UperRange subCauseRange {0, 255};

void checkCause(uint8_t cause)
{
    if (cause != stationaryVehicle && cause != dangerousSituation)
        throw cRuntimeError("Unsupported DENM cause %d", cause);
}
constexpr UperRange pathLength {0, 40};

void encodeSituationAndLocation(UperWriter& writer, const Denm& denm)
{
    writer.bits(0, 3); // Situation extensions and optional fields.
    writer.integer(denm.informationQuality, InformationQuality);
    writer.flag(false); // CauseCodeV2 extension marker.
    checkCause(denm.cause);
    writer.bits(denm.cause, 8);
    writer.integer(denm.subCause, subCauseRange);
    writer.bits(0, 4); // Location extensions and optional fields.
    writer.bits(0, 3); // Traces (1..7), one approaching path.
    writer.integer(denm.approachingPath.size(), pathLength);
    for (const auto& point : denm.approachingPath) {
        writer.flag(false); // No path delta time.
        writer.integer(point.latitude, DeltaLatitude);
        writer.integer(point.longitude, DeltaLongitude);
        writer.integer(point.altitude, DeltaAltitude);
    }
}

void decodeSituationAndLocation(UperReader& reader, Denm& denm)
{
    reader.expect(0, 3);
    denm.informationQuality = reader.integer(InformationQuality);
    reader.expect(0, 1);
    denm.cause = reader.bits(8);
    checkCause(denm.cause);
    denm.subCause = reader.integer(subCauseRange);
    reader.expect(0, 4);
    reader.expect(0, 3);
    const auto count = reader.integer(pathLength);
    if (count == 0)
        throw cRuntimeError("DENM approaching path is empty");
    for (int i = 0; i < count; ++i) {
        reader.expect(0, 1);
        RelativePosition point;
        point.latitude = reader.integer(DeltaLatitude);
        point.longitude = reader.integer(DeltaLongitude);
        point.altitude = reader.integer(DeltaAltitude);
        denm.approachingPath.push_back(point);
    }
}

}

std::vector<uint8_t> Denm::encode() const
{
    if (!cancellation && approachingPath.empty())
        throw cRuntimeError("An active DENM requires an approaching path");
    UperWriter writer;
    encodePduHeader(writer, denmMessageId, actionId.stationId);
    writer.bits(cancellation ? 0 : 6, 3); // Situation, location, and à la carte presence.
    writer.flag(false); // Management extensions.
    writer.flag(cancellation);
    writer.bits(0, 2); // No awareness distance or traffic direction.
    writer.flag(validityDuration != defaultValidity);
    writer.flag(false); // No transmissionInterval.
    writer.integer(actionId.stationId, StationId);
    writer.integer(actionId.sequenceNumber, SequenceNumber);
    writer.integer(detectionTime, TimestampIts);
    writer.integer(referenceTime, TimestampIts);
    if (cancellation)
        writer.flag(false); // Termination.isCancellation.
    eventPosition.encode(writer);
    if (validityDuration != defaultValidity)
        writer.integer(validityDuration, DeltaTimeSecond);
    writer.integer(stationType, TrafficParticipantType);
    if (!cancellation)
        encodeSituationAndLocation(writer, *this);
    return writer.bytes();
}

Denm Denm::decode(const std::vector<uint8_t>& bytes)
{
    UperReader reader(bytes);
    Denm denm;
    const auto station = decodePduHeader(reader, denmMessageId);
    const auto presence = reader.bits(3);
    reader.expect(0, 1);
    denm.cancellation = reader.flag();
    if (presence != (denm.cancellation ? 0 : 6))
        throw cRuntimeError("Unsupported DENM containers");
    reader.expect(0, 2);
    const bool validityPresent = reader.flag();
    reader.expect(0, 1);
    denm.actionId.stationId = reader.integer(StationId);
    if (station != denm.actionId.stationId)
        throw cRuntimeError("DENM PDU header and action origin differ");
    denm.actionId.sequenceNumber = reader.integer(SequenceNumber);
    denm.detectionTime = reader.integer(TimestampIts);
    denm.referenceTime = reader.integer(TimestampIts);
    if (denm.cancellation)
        reader.expect(0, 1);
    denm.eventPosition = ReferencePosition::decode(reader);
    if (validityPresent)
        denm.validityDuration = reader.integer(DeltaTimeSecond);
    denm.stationType = reader.integer(TrafficParticipantType);
    if (!denm.cancellation)
        decodeSituationAndLocation(reader, denm);
    reader.finish();
    return denm;
}

} // namespace inet::its
