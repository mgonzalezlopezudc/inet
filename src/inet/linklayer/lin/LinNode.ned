//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.lin;

import inet.common.SimpleModule;

//
// LIN responder with one optional unconditional frame, an optional
// event identifier and a subscription to all valid frames on its ~LinBus.
//
simple LinNode extends SimpleModule
{
    parameters:
        @class(LinNode);
        @display("i=block/ifcard");
        int frameId = default(-1); // Published frame ID (0..59), or -1 for a monitor.
        object data @mutable = default([]); // Data bytes to publish. For event publishers the node fills the first byte with the unconditional PID.
        object dataUpdates = default([]); // Ordered, timestamped replacements, e.g. [{time: 5ms, data: [1, 2]}].
        int eventId = default(-1); // Respond to this header only after an update, or -1 to disable.
        bool initiallyUpdated = default(false); // Make the initial sample eligible for an event response.
        bool classicChecksum = default(false); // Exclude the protected ID from the checksum.
        double wakeTime @unit(s) = default(-1s); // Start a wake pulse then, or use a negative value to disable.
        double wakeDuration @unit(s) = default(250us); // Dominant pulse duration from 250 us to 5 ms.
        bool suppressResponse = default(false); // Model an unavailable publisher.
        bool corruptChecksum = default(false); // Flip the low bit of each transmitted checksum.
        @signal[linFrameReceived](type=inet::Packet); // Successful completed frame, including own transmissions.
        @statistic[linFrameReceived](record=count);
    gates:
        inout bus; // Direct connection to one bus port.
        input dataIn @loose; // Optional fixed-length payload replacements without a header or checksum.
}
