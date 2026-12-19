//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.automotive.vehicle;

import inet.common.SimpleModule;

// Forward CAN ID 0x100 or a decapsulated eight-byte Ethernet command to
// each outgoing path. Replication happens at the application layer.
simple VehicleCommandAdapter extends SimpleModule
{
    parameters:
        bool canInput = default(true);
        @class(::inet::automotive::VehicleCommandAdapter);
        @display("i=block/fork");
    gates:
        input in;
        output out[];
}

// A completed LIN frame creates one telemetry packet on a dedicated link.
simple LinTelemetry extends SimpleModule
{
    parameters:
        string sourceModule = default("^.master"); // Bus or cluster that emits linFrame
        @class(::inet::automotive::LinTelemetry);
        @display("i=block/source");
    gates:
        output out;
}
