//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its;

import inet.common.SimpleModule;

//
// Generates a fixed broadcast offered load over an ITS-G5 interface and records delivery.
//
// Designed for MAC and DCC benchmarking directly above ~ItsG5Interface without
// GeoNetworking or BTP overhead. Emits `packetCount` fixed-size broadcast packets
// tagged with EDCA user priorities mapped from `trafficClass` (0..3 -> UP 7, 5, 3, 1),
// monitors radio transmissions and DCC deferrals, and records `submitted`,
// `transmitted`, `received`, `deferred`, `airtime`, and `meanDeliveryDelay` scalars.
//
// @see ~ItsG5Interface, ~ItsG5Dcc
//
simple ItsG5ReplayEndpoint extends SimpleModule
{
    parameters:
        int packetCount = default(0); // Total number of broadcast workload packets to generate (0 disables generation).
        int payloadBytes @unit(B) = default(1200B); // Fixed payload length in bytes per generated packet (1..1400 B).
        double startTime @unit(s) = default(120ms); // Simulation time at which the first workload packet is emitted.
        double packetInterval @unit(s) = default(4ms); // Constant interval between consecutive generated packets.
        int trafficClass = default(2); // ITS-G5 traffic class (0..3) mapped to EDCA user priority (7, 5, 3, or 1).
        string radioModule; // Module path to the local radio monitored for `transmissionEnded` events and airtime.
        string channelAccessModule; // Module path to the MAC/DCC channel access module monitored for `dataTransmissionDeferred` signals.
        @class(ItsG5ReplayEndpoint);
        @display("i=block/app");
    gates:
        input in; // Incoming packets received from the ~ItsG5Interface upper layer gate.
        output out; // Outgoing broadcast workload packets sent to the ~ItsG5Interface upper layer gate.
}
