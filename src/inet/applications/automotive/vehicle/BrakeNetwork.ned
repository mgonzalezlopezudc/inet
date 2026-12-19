//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.automotive.vehicle;

import inet.applications.canapp.CanApp;
import inet.applications.flexray.FlexRayDemoApp;
import inet.common.SimpleModule;

// Send an eight-byte CAN data frame when the DENM service accepts an
// electronic brake warning. By default the first warning triggers one fixed
// frame. Multi-event mode sends the combined state on each change.
simple BrakeCanApp extends CanApp
{
    parameters:
        string denmModule = default("^.^.rear.denm");
        bool multiEvent = default(false); // Encode active warnings and cancellations as numbered snapshots.
        double deceleration @unit(mps2) = default(4.5mps2); // Requested magnitude in 0.1 m/s² increments (0.1 to 12.7).
        startTime = -1s;
        frameFormat = default("cbff");
        dlc = -1;
        payloadLength = 8B;
        payloadPattern = "constant";
        fillByte = 170;
        rtr = false;
        autoReplyRtr = false;
        useIsoTp = false;
        @class(::inet::automotive::BrakeCanApp);
        @lifecycleSupport;
        @signal[brakeCommand](type=long);
        @signal[brakeCommandSerial](type=long); // Snapshot serial. Details carry the DENM that triggered this snapshot.
        @signal[brakeActionCount](type=long); // Number of active warning IDs in each outgoing snapshot.
        @statistic[brakeCommand](record=vector,count);
        @statistic[brakeCommandSerial](record=vector);
        @statistic[brakeActionCount](record=vector);
}

// Apply brake requests from the configured FlexRay slot. The default profile
// holds the first fixed request once. In multi-event mode the latest valid
// snapshot replaces the target and retains its original expiration time.
simple BrakeActuator extends FlexRayDemoApp
{
    parameters:
        string mobilityModule = default("^.^.^.rear.mobility");
        double holdTime @unit(s) = default(1s); // Used only in single-command mode.
        bool multiEvent = default(false);
        int brakeSlot = default(3); // FlexRay slot containing brake commands.
        int brakeChannel = default(0); // A (0), B (1), or either (-1) with duplicate suppression.
        double controlInterval @unit(s) = default(10ms); // Time between speed cap updates in multi-event mode.
        @class(::inet::automotive::BrakeActuator);
        @lifecycleSupport;
        @signal[brakeApplied](type=long);
        @signal[brakeReleased](type=long);
        @signal[brakeSerial](type=long); // Details carry the accepted command packet.
        @statistic[brakeApplied](record=vector,count);
        @statistic[brakeReleased](record=vector,count);
        @statistic[brakeSerial](record=vector);
}

// Apply the same numbered brake snapshots as ~BrakeActuator after a
// transport adapter has removed the CAN or Ethernet header. Retransmitted
// snapshots do not restart the braking ramp or extend the deadline.
simple BrakeCommandSink extends SimpleModule
{
    parameters:
        string mobilityModule = default("^.rear.mobility");
        string transport = default("Ethernet"); // Transport name in event logs.
        double controlInterval @unit(s) = default(10ms); // Time between speed cap updates.
        @class(::inet::automotive::BrakeCommandSink);
        @display("i=block/control");
        @lifecycleSupport;
        @signal[brakeApplied](type=long);
        @signal[brakeReleased](type=long);
        @signal[brakeSerial](type=long); // Details carry the accepted command packet.
        @statistic[brakeApplied](record=vector,count);
        @statistic[brakeReleased](record=vector,count);
        @statistic[brakeSerial](record=vector);
    gates:
        input in; // Eight application bytes, optionally padded.
}
