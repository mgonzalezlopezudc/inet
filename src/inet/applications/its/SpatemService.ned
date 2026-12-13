//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its;

import inet.common.SimpleModule;

//
// ETSI ITS facilities service for publishing and receiving SPATEM signal states.
//
// Encodes intersection signal phase and timing snapshots into UPER-compressed
// ~SpatemPacket payloads and transmits each snapshot once per `publish()` call
// over BTP-B (port 2004) and ~GeoNetworking Single-Hop Broadcast (SHB). Incoming
// SPATEMs received via BTP-B are decoded and emitted on `spatemReceived` for
// local subscribers such as ~IntersectionObservationApp.
//
// @see ~SpatemPacket, ~MapemService, ~IntersectionObservationApp, ~SumoIntersectionStateProvider, ~Btp
//
simple SpatemService extends SimpleModule
{
    parameters:
        int stationId; // Originating 32-bit RSU ITS station identifier stamped into published SPATEM PDUs.
        @class(SpatemService);
        @display("i=block/app");
        @signal[spatemSubmitted](type=inet::Packet); // Emitted whenever a SPATEM packet is submitted to BTP.
        @signal[spatemReceived](type=inet::Packet); // Emitted with an `InfrastructureMessageIndication<its::Spatem>` details object upon valid reception.
        @statistic[spatemSubmitted](record=count); // Total number of SPATEM packets submitted to BTP.
        @statistic[spatemReceived](record=count); // Total number of valid SPATEM packets received.
    gates:
        input lowerLayerIn; // Incoming SPATEM packets delivered by ~Btp on port 2004.
        output lowerLayerOut; // Outgoing SPATEM packets submitted to ~Btp on port 2004.
}
