//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ITSFACILITIESCODEC_H
#define __INET_ITSFACILITIESCODEC_H

#include <tuple>

#include "inet/applications/its/Uper.h"
#include "inet/common/geometry/common/GeographicCoordinateSystem.h"

namespace inet::its {

/**
 * ASN.1 ReferencePosition data structure used across CAM and DENM PDUs.
 */
struct ReferencePosition
{
    int32_t latitude = 900000001;  ///< Latitude in 1e-7 degrees (900000001 = unavailable).
    int32_t longitude = 1800000001; ///< Longitude in 1e-7 degrees (1800000001 = unavailable).
    uint16_t semiMajor = 4095;     ///< Position confidence ellipse semi-major axis in cm (4095 = unavailable).
    uint16_t semiMinor = 4095;     ///< Position confidence ellipse semi-minor axis in cm (4095 = unavailable).
    uint16_t orientation = 3601;   ///< Confidence ellipse orientation in 0.1 degrees (3601 = unavailable).
    int32_t altitude = 800001;     ///< Altitude in cm (800001 = unavailable).
    uint8_t altitudeConfidence = 15; ///< Altitude confidence index (15 = unavailable).

    /**
     * Converts a WGS-84 GeoCoord into an ETSI ReferencePosition.
     *
     * @param geographic Input geographic coordinate.
     * @return Populated ReferencePosition with unavailable confidence fields.
     */
    static ReferencePosition fromGeographic(const GeoCoord& geographic);

    /**
     * Encodes this ReferencePosition into a UPER bit stream.
     *
     * @param writer Destination UPER writer.
     */
    void encode(UperWriter& writer) const;

    /**
     * Decodes a ReferencePosition from a UPER bit stream.
     *
     * @param reader Source UPER reader.
     * @return Decoded ReferencePosition.
     */
    static ReferencePosition decode(UperReader& reader);
};

/**
 * Cooperative Awareness Message (CAM) PDU representation and UPER codec.
 */
struct INET_API Cam
{
    static constexpr int port = 2001; ///< Well-known BTP destination port for CAM.

    uint32_t stationId = 0;            ///< Originating ITS station identifier.
    uint16_t generationDeltaTime = 0;  ///< TimestampIts modulo 65536 ms.
    uint8_t stationType = 5;           ///< TrafficParticipantType (5 = passengerCar, 15 = roadSideUnit).
    ReferencePosition position;        ///< Basic container reference position.
    uint16_t heading = 3601;           ///< Heading in 0.1 degrees from north (3601 = unavailable).
    uint16_t speed = 16383;            ///< Speed in 0.01 m/s (16383 = unavailable).
    bool lowFrequency = false;         ///< Whether the LowFrequencyContainer is included.
    bool veryLowFrequency = false;     ///< Whether the VeryLowFrequency extension container is included.

    /**
     * Returns true if this CAM originates from a roadside unit (stationType == 15).
     *
     * @return True when @c stationType equals 15 (roadSideUnit), false otherwise.
     */
    bool isRoadsideUnit() const { return stationType == 15; }

    /**
     * Encodes this CAM into UPER wire bytes.
     *
     * @return UPER-encoded CAM PDU bytes.
     */
    std::vector<uint8_t> encode() const;

    /**
     * Decodes a CAM from UPER wire bytes.
     *
     * @param bytes UPER-encoded CAM PDU bytes.
     * @return Decoded Cam structure.
     */
    static Cam decode(const std::vector<uint8_t>& bytes);
};

/**
 * Unique identifier of a DENM event action (originating station ID and sequence number).
 */
struct DenmActionId
{
    uint32_t stationId = 0;      ///< Originating ITS station ID.
    uint16_t sequenceNumber = 0; ///< Sequence number allocated by the originating station.

    /**
     * Strict weak ordering by (stationId, sequenceNumber) for associative containers.
     *
     * @param other Action ID to compare against.
     * @return True if this action ID precedes @p other.
     */
    bool operator<(const DenmActionId& other) const
    {
        return std::tie(stationId, sequenceNumber) < std::tie(other.stationId, other.sequenceNumber);
    }
};

/**
 * Delta geographic offset used in DENM approaching-path traces.
 */
struct RelativePosition
{
    int32_t latitude = 0;  ///< Delta latitude in 1e-7 degrees.
    int32_t longitude = 0; ///< Delta longitude in 1e-7 degrees.
    int16_t altitude = 0;  ///< Delta altitude in cm.
};

/**
 * Decentralized Environmental Notification Message (DENM) PDU representation and UPER codec.
 */
class INET_API Denm
{
  public:
    static constexpr int port = 2002;           ///< Well-known BTP destination port for DENM.
    static constexpr int defaultValidity = 600; ///< Default DENM validity duration in seconds.

    DenmActionId actionId;                        ///< Action identifier (station ID and sequence number).
    int64_t detectionTime = 0;                    ///< Event detection TimestampIts in milliseconds.
    int64_t referenceTime = 0;                    ///< Last update/cancellation TimestampIts in milliseconds.
    ReferencePosition eventPosition;              ///< Geographic position of the reported event.
    uint32_t validityDuration = defaultValidity;  ///< Event validity duration in seconds.
    uint8_t stationType = 5;                      ///< Originating station's TrafficParticipantType.
    bool cancellation = false;                    ///< True if this DENM terminates an active action.
    uint8_t informationQuality = 7;               ///< Information quality level [0, 7].
    uint8_t cause = 94;                           ///< CauseCodeChoice index, 94 (stationary) or 99 (dangerous situation).
    uint8_t subCause = 2;                         ///< Sub-cause in the selected alternative.
    std::vector<RelativePosition> approachingPath; ///< Event path trace points relative to eventPosition.

    /**
     * Encodes this DENM into UPER wire bytes.
     *
     * @return UPER-encoded DENM PDU bytes.
     */
    std::vector<uint8_t> encode() const;

    /**
     * Decodes a DENM from UPER wire bytes.
     *
     * @param bytes UPER-encoded DENM PDU bytes.
     * @return Decoded Denm object.
     */
    static Denm decode(const std::vector<uint8_t>& bytes);
};

/**
 * Writes the common ETSI ITS PDU header (protocol version 2, message ID, station ID).
 *
 * @param writer Destination UPER writer.
 * @param messageId Facilities message ID (e.g., 1=DENM, 2=CAM, 4=SPATEM, 5=MAPEM).
 * @param stationId Originating ITS station identifier.
 */
void encodePduHeader(UperWriter& writer, uint8_t messageId, uint32_t stationId);

/**
 * Reads and validates the common ETSI ITS PDU header and returns the station ID.
 *
 * @param reader Source UPER reader.
 * @param messageId Expected facilities message ID.
 * @return Decoded originating station ID.
 */
uint32_t decodePduHeader(UperReader& reader, uint8_t messageId);

} // namespace inet::its

#endif
