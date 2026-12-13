//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.flexray;

import inet.common.SimpleModule;

//
// Active star coupler for one FlexRay channel with contention setup-window selection, dynamic shortening propagation, and branch isolation.
//
// Connects multiple branch links (`branch[]`) and forwards selected incoming
// wire signals after `forwardingDelay` to all other enabled branches, advancing
// mid-frame encoding offsets and propagating dynamic transmission-shortening
// updates (`txUpdate`). Concurrent contenders arriving within `setupWindow` of
// the first selected ingress are also admitted. When `initiallyAsleep` is
// `true`, forwarding remains suppressed until a valid wakeup pattern is detected
// on an enabled branch and `wakeupReactionTime` elapses. Supports scripted
// `<set-branch-state module="..." branch="..." enabled="true|false"/>` commands
// from ~ScenarioManager via `IScriptable`.
//
// @see ~FlexRayPhy, ~FlexRayWire, ~WireJunction, ~ScenarioManager
//
simple FlexRayActiveStar extends SimpleModule
{
    parameters:
        bool initiallyAsleep = default(false); // Starts the star coupler in low-power sleep mode until woken by a valid wakeup pattern on an enabled branch.
        string disabledBranches = default(""); // Space-separated zero-based `branch[]` indices that start disabled.
        double forwardingDelay @unit(s) = default(100ns); // Internal propagation delay from ingress arrival to forwarding on other enabled branches.
        double setupWindow @unit(s) = default(500ns); // Contention admission window (up to `500ns`) following the first selected ingress for admitting concurrent contenders.
        double wakeupReactionTime @unit(s) = default(70us); // Delay (up to `70us`) after wakeup pattern detection before forwarding becomes enabled.
        @class(::inet::flexray::FlexRayActiveStar);
        @signal[starWakeupDetected](type=long);
        @signal[starState](type=long);
        @signal[branchForwarded](type=cPacket);
        @signal[branchShortened](type=long);
        @signal[branchStateChanged](type=long);
        @statistic[branchStateChanged](record=vector?);
    gates:
        inout branch[]; // Bidirectional branch ports connecting to ~FlexRayPhy or ~FlexRayFaultLink segments via ~FlexRayWire.
}
