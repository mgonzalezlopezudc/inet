//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.lin;

import inet.common.SimpleModule;

//
// Single-master LIN bus with cyclic schedules. Without a schedule XML
// document it uses frameIds and dataLengths with equal slot durations.
// Connect each port directly to a ~LinNode. The bus owns wire timing. It
// delivers each header to every node and broadcasts the completed frame
// after its response bytes have occupied the wire.
//
simple LinBus extends SimpleModule
{
    parameters:
        @class(LinBus);
        @display("i=block/bus");
        double bitrate @unit(bps) = default(19200bps); // Nominal bit rate.
        double slotDuration @unit(s) = default(10ms); // Time between header starts.
        object frameIds = default([]); // Legacy ordered list of signal identifiers (0..59).
        object dataLengths = default([]); // Corresponding expected response data sizes (1..8 bytes).
        xml schedule = default(xml("<lin/>")); // Frame definitions and named schedules, with durations per slot.
        string activeSchedule @mutable = default(""); // Requested table, empty selects the first. Applied at the next slot boundary.
        double responseDelay @unit(s) = default(0s); // Modeled time between header and response, within the slot.
        object masterUpdates = default([]); // Samples for sporadic members, e.g. [{time: 1ms, id: 8, data: [1, 2]}]. Direct polls in other tables use the latest bytes, initially zero.
        double wakeDelay @unit(s) = default(10ms); // Cluster readiness delay after a wake pulse.
        double inactivityTimeout @unit(s) = default(4s); // Time without bus activity before sleep, from 4 to 10 seconds.
        @signal[linHeader](type=long); // Protected ID at header start.
        @signal[linResponse](type=inet::Packet); // Publisher response as received by the bus before validation.
        @signal[linFrame](type=inet::Packet); // Complete valid frame, starting with the sync byte.
        @signal[linMissingResponse](type=long); // Frame ID at the unanswered slot boundary.
        @signal[linInvalidResponse](type=long); // Frame ID on a length or checksum error.
        @signal[linCollision](type=long); // Event identifier when multiple publishers respond.
        @signal[linSleepByte](type=long); // Each byte of the completed go-to-sleep command, in order.
        @signal[linWake](type=long); // Wake message received at the modeled pulse trailing edge.
        @signal[linSleeping](type=bool); // Cluster suspended after go-to-sleep or inactivity, cleared on wake.
        @statistic[linHeader](record=count,vector);
        @statistic[linFrame](record=count);
        @statistic[linMissingResponse](record=count,vector);
        @statistic[linInvalidResponse](record=count,vector);
        @statistic[linCollision](record=count,vector);
        @statistic[linSleepByte](record=vector);
        @statistic[linWake](record=vector);
        @statistic[linSleeping](record=vector);
    gates:
        inout port[]; // Direct connections to publishers and subscribers.
}
