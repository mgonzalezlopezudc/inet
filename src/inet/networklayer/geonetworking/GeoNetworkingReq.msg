//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.TagBase;
import inet.networklayer.geonetworking.GeoNetworkingBasicHeader;

namespace inet;

//
// Request tag specifying GeoNetworking transmission parameters for outgoing upper-layer packets.
//
// Attached by transport protocols (such as ~Btp) or facilities applications
// before sending a packet to ~GeoNetworking. Selects Single-Hop Broadcast
// (`geoBroadcast = false`) or multi-hop GeoBroadcast (`geoBroadcast = true`),
// along with traffic class, lifetime, destination area, store-carry-forward
// buffering, and hop limit.
//
// @see ~GeoNetworking, ~GeoNetworkingInd, ~GeoNetworkingArea, ~GeoNetworkingNextHeader
//
class GeoNetworkingReq extends TagBase
{
    GeoNetworkingNextHeader nextHeader = GEO_NETWORKING_ANY; // Upper-layer protocol identifier written into the Common Header.
    uint8_t trafficClass = 0; // GeoNetworking traffic class (0..3) mapped to EDCA user priority.
    simtime_t lifetime = 60; // Requested packet lifetime (encoded into Basic Header format, capped at 600 s).
    bool geoBroadcast = false; // False for Single-Hop Broadcast (SHB), true for multi-hop GeoBroadcast (GBC).
    GeoNetworkingArea destination; // Geographical target area used when `geoBroadcast` is true.
    bool storeCarryForward = false; // Enables store-carry-forward buffering when no immediate next hop exists (GeoBroadcast only).
    uint8_t hopLimit = 10; // Maximum number of forwarding hops for GeoBroadcast packets.
}

//
// Indication tag delivering GeoNetworking metadata on incoming packets to upper layers.
//
// Attached by ~GeoNetworking when passing decoded SHB or GeoBroadcast payloads up
// to ~Btp or higher-layer services.
//
// @see ~GeoNetworking, ~GeoNetworkingReq, ~GeoNetworkingLongPositionVector, ~GeoNetworkingArea
//
class GeoNetworkingInd extends TagBase
{
    GeoNetworkingNextHeader nextHeader; // Upper-layer protocol identifier decoded from the Common Header.
    uint8_t trafficClass; // Decoded traffic class byte from the Common Header.
    simtime_t remainingLifetime; // Remaining packet lifetime decoded from the Basic Header.
    GeoNetworkingLongPositionVector sourcePosition; // Originating station's Long Position Vector.
    bool geoBroadcast = false; // True if received as a GeoBroadcast packet, false if received as an SHB packet.
    GeoNetworkingArea destination; // Target geographical area (populated when `geoBroadcast` is true).
    uint8_t remainingHopLimit = 1; // Remaining hop limit at delivery.
}
