//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.packet.chunk.Chunk;
import inet.linklayer.common.MacAddress;

namespace inet;

enum GeoNetworkingNextHeader
{
    GEO_NETWORKING_ANY = 0;
    GEO_NETWORKING_BTP_A = 1;
    GEO_NETWORKING_BTP_B = 2;
    GEO_NETWORKING_IPV6 = 3;
}

enum GeoNetworkingHeaderType
{
    GEO_NETWORKING_BEACON = 1;
    GEO_NETWORKING_GEOBROADCAST = 4;
    GEO_NETWORKING_TOPOLOGICAL_BROADCAST = 5;
}

// ETSI TS 103 836-4-1 V2.2.1, Table 2.
struct GeoNetworkingLongPositionVector
{
    uint16_t addressControl;
    MacAddress address;
    uint32_t timestamp;
    int32_t latitude;
    int32_t longitude;
    bool accurate;
    int16_t speed;
    uint16_t heading;
}

struct GeoNetworkingCircularArea
{
    int32_t latitude;
    int32_t longitude;
    uint16_t radius;
}

// ETSI TS 103 836-4-1 V2.2.1, Table 4.
class GeoNetworkingBasicHeader extends FieldsChunk
{
    chunkLength = B(4);
    uint8_t version = 1;
    uint8_t nextHeader = 1;
    uint8_t reserved = 0;
    uint8_t lifetime;
    uint8_t remainingHopLimit = 1;
}

// ETSI TS 103 836-4-1 V2.2.1, Table 7.
class GeoNetworkingCommonHeader extends FieldsChunk
{
    chunkLength = B(8);
    uint8_t nextHeader;
    uint8_t nextHeaderReserved = 0;
    uint8_t headerType;
    uint8_t headerSubtype = 0;
    uint8_t trafficClass;
    uint8_t flags;
    uint16_t payloadLength;
    uint8_t maximumHopLimit = 1;
    uint8_t reserved = 0;
}

class GeoNetworkingBeaconHeader extends FieldsChunk
{
    chunkLength = B(24);
    GeoNetworkingLongPositionVector sourcePosition;
}

class GeoNetworkingShbHeader extends FieldsChunk
{
    chunkLength = B(28);
    GeoNetworkingLongPositionVector sourcePosition;
    uint32_t mediaDependentData = 0;
}

// ETSI TS 103 836-4-1 V2.2.1, Table 14. Circular destination area.
class GeoNetworkingGbcHeader extends FieldsChunk
{
    chunkLength = B(44);
    uint16_t sequenceNumber;
    uint16_t reserved = 0;
    GeoNetworkingLongPositionVector sourcePosition;
    GeoNetworkingCircularArea area;
    uint16_t distanceB = 0;
    uint16_t angle = 0;
    uint16_t areaReserved = 0;
}
