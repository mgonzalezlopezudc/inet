//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.packet.chunk.Chunk;
import inet.linklayer.common.MacAddress;

namespace inet;

//
// Identifies the upper-layer protocol carried in a GeoNetworking packet.
//
// Corresponds to the `NH` (Next Header) field in ~GeoNetworkingCommonHeader per
// ETSI TS 103 836-4-1 V2.2.1 Table 7.
//
// @see ~GeoNetworkingCommonHeader, ~GeoNetworkingReq, ~GeoNetworkingInd
//
enum GeoNetworkingNextHeader
{
    GEO_NETWORKING_ANY = 0; // Unspecified upper-layer protocol (used by Beacons).
    GEO_NETWORKING_BTP_A = 1; // Interactive Basic Transport Protocol (~BtpAHeader).
    GEO_NETWORKING_BTP_B = 2; // Non-interactive Basic Transport Protocol (~BtpBHeader).
    GEO_NETWORKING_IPV6 = 3; // IPv6 over GeoNetworking.
}

//
// Identifies the GeoNetworking packet type in ~GeoNetworkingCommonHeader.
//
// Corresponds to the `HT` (Header Type) field per ETSI TS 103 836-4-1 V2.2.1 Table 8.
//
// @see ~GeoNetworkingCommonHeader, ~GeoNetworkingBeaconHeader, ~GeoNetworkingShbHeader, ~GeoNetworkingGbcHeader
//
enum GeoNetworkingHeaderType
{
    GEO_NETWORKING_BEACON = 1; // Periodic single-hop Beacon packet (~GeoNetworkingBeaconHeader).
    GEO_NETWORKING_GEOBROADCAST = 4; // Multi-hop GeoBroadcast packet (~GeoNetworkingGbcHeader).
    GEO_NETWORKING_TOPOLOGICAL_BROADCAST = 5; // Topologically scoped broadcast, subtype 0 for Single-Hop Broadcast (~GeoNetworkingShbHeader).
}

//
// ETSI TS 103 836-4-1 V2.2.1 Table 2 Long Position Vector (24 bytes).
//
// Carries a station's GeoNetworking address, ITS position timestamp, WGS-84
// coordinates, accuracy flag, speed, and heading inside Beacon, SHB, and
// GeoBroadcast extended headers.
//
// @see ~GeoNetworkingBeaconHeader, ~GeoNetworkingShbHeader, ~GeoNetworkingGbcHeader, ~GeoNetworkingInd
//
struct GeoNetworkingLongPositionVector
{
    uint16_t addressControl; // Encoded GN_ADDR prefix containing manual/auto flag, 5-bit station type, and country code.
    MacAddress address; // 48-bit interface MAC address used as the GeoNetworking MID.
    uint32_t timestamp; // Lower 32 bits of TAI `TimestampIts` in milliseconds when the position was sampled.
    int32_t latitude; // WGS-84 latitude in 1e-7 degrees (positive north).
    int32_t longitude; // WGS-84 longitude in 1e-7 degrees (positive east).
    bool accurate; // Position Accuracy Indicator (PAI): true when position confidence satisfies the standard bound.
    int16_t speed; // Signed ground speed in 0.01 m/s (15-bit signed range).
    uint16_t heading; // Heading clockwise from true north in 0.1 degrees [0, 3599].
}

//
// Geometric shape of a GeoBroadcast geographical destination area.
//
// Corresponds to the `HST` (Header Subtype) field when `headerType` is
// `GEO_NETWORKING_GEOBROADCAST` per ETSI TS 103 836-4-1 V2.2.1 Table 8.
//
// @see ~GeoNetworkingArea, ~GeoNetworkingGbcHeader
//
enum GeoNetworkingAreaShape
{
    GEO_NETWORKING_CIRCLE = 0; // Circular destination area defined by radius `distanceA`.
    GEO_NETWORKING_RECTANGLE = 1; // Oriented rectangular destination area defined by half-lengths `distanceA`, `distanceB`, and `angle`.
    GEO_NETWORKING_ELLIPSE = 2; // Oriented elliptical destination area defined by semi-axes `distanceA`, `distanceB`, and `angle`.
}

//
// Geographical destination area descriptor used in ~GeoNetworkingReq and ~GeoNetworkingInd.
//
// Coordinates use 1e-7 degrees; dimensions use meters; orientation uses degrees
// clockwise from geographic north.
//
// @see ~GeoNetworkingAreaShape, ~GeoNetworkingReq, ~GeoNetworkingInd, ~GeoNetworkingGbcHeader
//
struct GeoNetworkingArea
{
    int32_t latitude; // Area center WGS-84 latitude in 1e-7 degrees.
    int32_t longitude; // Area center WGS-84 longitude in 1e-7 degrees.
    uint16_t distanceA; // Radius (circle) or long half-axis (rectangle/ellipse) in meters.
    uint16_t distanceB = 0; // Short half-axis in meters (0 for circle).
    uint16_t angle = 0; // Azimuth of the long axis clockwise from geographic north in degrees [0, 359] (0 for circle).
    GeoNetworkingAreaShape shape = GEO_NETWORKING_CIRCLE; // Destination area geometry shape.
}

//
// ETSI TS 103 836-4-1 V2.2.1 Table 4 GeoNetworking Basic Header (4 bytes).
//
// Precedes ~GeoNetworkingCommonHeader on every GeoNetworking packet and carries
// protocol version, next-header type (unsecured = 1), encoded packet lifetime,
// and remaining hop limit.
//
// @see ~GeoNetworkingCommonHeader, ~GeoNetworking
//
class GeoNetworkingBasicHeader extends FieldsChunk
{
    chunkLength = B(4);
    uint8_t version = 1; // GeoNetworking protocol version (1 for ETSI TS 103 836-4-1).
    uint8_t nextHeader = 1; // Basic header Next Header (1 = Common Header for unsecured packets).
    uint8_t reserved = 0; // Reserved octet set to 0.
    uint8_t lifetime; // Encoded packet lifetime (6-bit multiplier and 2-bit base per Table 6).
    uint8_t remainingHopLimit = 1; // Remaining hop count decremented at each forwarding hop.
}

//
// ETSI TS 103 836-4-1 V2.2.1 Table 7 GeoNetworking Common Header (8 bytes).
//
// Follows ~GeoNetworkingBasicHeader and specifies the upper-layer protocol,
// packet type and subtype, traffic class, station mobility flags, payload length,
// and maximum hop limit.
//
// @see ~GeoNetworkingBasicHeader, ~GeoNetworkingNextHeader, ~GeoNetworkingHeaderType, ~GeoNetworking
//
class GeoNetworkingCommonHeader extends FieldsChunk
{
    chunkLength = B(8);
    uint8_t nextHeader; // Upper-layer protocol identifier (~GeoNetworkingNextHeader).
    uint8_t nextHeaderReserved = 0; // Reserved 4-bit nibble set to 0.
    uint8_t headerType; // GeoNetworking packet type (~GeoNetworkingHeaderType).
    uint8_t headerSubtype = 0; // Packet subtype (0 for Beacon/SHB; ~GeoNetworkingAreaShape for GeoBroadcast).
    uint8_t trafficClass; // Traffic class field (low bits encode TC 0..3; bit `0x80` encodes store-carry-forward).
    uint8_t flags; // Bit flags (bit `0x80` set for mobile ITS stations, cleared for stationary stations).
    uint16_t payloadLength; // Length of the encapsulated transport/network payload in bytes.
    uint8_t maximumHopLimit = 1; // Initial maximum hop limit configured by the source station.
    uint8_t reserved = 0; // Reserved octet set to 0.
}

//
// ETSI TS 103 836-4-1 V2.2.1 GeoNetworking Beacon extended header (24 bytes).
//
// Follows ~GeoNetworkingCommonHeader when `headerType` is `GEO_NETWORKING_BEACON`
// and carries the sender's ~GeoNetworkingLongPositionVector.
//
// @see ~GeoNetworkingCommonHeader, ~GeoNetworkingLongPositionVector, ~GeoNetworking
//
class GeoNetworkingBeaconHeader extends FieldsChunk
{
    chunkLength = B(24);
    GeoNetworkingLongPositionVector sourcePosition; // Originating station's Long Position Vector.
}

//
// ETSI TS 103 836-4-1 V2.2.1 GeoNetworking Single-Hop Broadcast (SHB) extended header (28 bytes).
//
// Follows ~GeoNetworkingCommonHeader when `headerType` is
// `GEO_NETWORKING_TOPOLOGICAL_BROADCAST` with subtype 0. Carries the sender's
// position vector and optional ETSI TS 103 836-4-2 DCC congestion report in
// `mediaDependentData`.
//
// @see ~GeoNetworkingCommonHeader, ~GeoNetworkingLongPositionVector, ~GeoNetworking
//
class GeoNetworkingShbHeader extends FieldsChunk
{
    chunkLength = B(28);
    GeoNetworkingLongPositionVector sourcePosition; // Originating station's Long Position Vector.
    uint32_t mediaDependentData = 0; // Media-dependent field encoding local CBR, one-hop CBR, and EIRP when congestion reporting is enabled.
}

//
// ETSI TS 103 836-4-1 V2.2.1 Table 15 GeoNetworking GeoBroadcast (GBC) extended header (44 bytes).
//
// Follows ~GeoNetworkingCommonHeader when `headerType` is
// `GEO_NETWORKING_GEOBROADCAST`. The Common Header `headerSubtype` specifies the
// ~GeoNetworkingAreaShape of the target destination region.
//
// @see ~GeoNetworkingCommonHeader, ~GeoNetworkingAreaShape, ~GeoNetworkingLongPositionVector, ~GeoNetworking
//
class GeoNetworkingGbcHeader extends FieldsChunk
{
    chunkLength = B(44);
    uint16_t sequenceNumber; // Source-assigned sequence number used for duplicate packet detection.
    uint16_t reserved = 0; // Reserved 16-bit field set to 0.
    GeoNetworkingLongPositionVector sourcePosition; // Originating station's Long Position Vector.
    int32_t latitude; // Target area center WGS-84 latitude in 1e-7 degrees.
    int32_t longitude; // Target area center WGS-84 longitude in 1e-7 degrees.
    uint16_t distanceA; // Target area radius (circle) or long half-axis (rectangle/ellipse) in meters.
    uint16_t distanceB = 0; // Target area short half-axis in meters (0 for circle).
    uint16_t angle = 0; // Target area azimuth clockwise from north in degrees (0 for circle).
    uint16_t areaReserved = 0; // Reserved 16-bit area field set to 0.
}
