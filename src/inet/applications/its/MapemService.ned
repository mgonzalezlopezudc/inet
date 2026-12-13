//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its;

import inet.common.SimpleModule;

//
// ETSI ITS facilities service for publishing and receiving MAPEM lane topologies.
//
// Encodes an intersection topology into UPER-compressed ~MapemPacket payloads
// and periodically transmits it over BTP-B (port 2003) and ~GeoNetworking
// Single-Hop Broadcast (SHB) every `repeatInterval`. Incoming MAPEMs received
// via BTP-B are decoded and emitted on `mapemReceived` for local observers such
// as ~IntersectionObservationApp.
//
// @see ~MapemPacket, ~SpatemService, ~IntersectionObservationApp, ~SumoIntersectionStateProvider, ~Btp
//
simple MapemService extends SimpleModule
{
    parameters:
        int stationId; // Originating 32-bit RSU ITS station identifier stamped into published MAPEM PDUs.
        double repeatInterval @unit(s) = default(1s); // Period between repeated transmissions of the active intersection topology.
        @class(MapemService);
        @display("i=block/app");
        @signal[mapemSubmitted](type=inet::Packet); // Emitted whenever a MAPEM packet is submitted to BTP.
        @signal[mapemReceived](type=inet::Packet); // Emitted with an `InfrastructureMessageIndication<its::Mapem>` details object upon valid reception.
        @statistic[mapemSubmitted](record=count); // Total number of MAPEM packets submitted to BTP.
        @statistic[mapemReceived](record=count); // Total number of valid MAPEM packets received.
    gates:
        input lowerLayerIn; // Incoming MAPEM packets delivered by ~Btp on port 2003.
        output lowerLayerOut; // Outgoing MAPEM packets submitted to ~Btp on port 2003.
}
