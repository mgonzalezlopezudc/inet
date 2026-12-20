// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.vdes;

import inet.common.SimpleModule;

// Coordinates AIS, ASM and VDE transmitters on one station. A candidate check does not
// reserve airtime. The MAC claims the interval when transmission starts, and the
// coordinator retains it to check overlapping receptions.
//
simple VdesTransmissionCoordinator extends SimpleModule
{
    parameters:
        string aisMacModule = default("^.aisMac"); // Path to the AIS MAC whose commitments constrain other services.
        string asmMacModule = default(""); // Path to the ASM MAC. Leave empty when absent.
        string terMacModule = default(""); // Path to the terrestrial VDE MAC. Leave empty when absent.
        string satMacModule = default(""); // Path to the satellite VDE MAC. Leave empty when absent.
        double historyRetention @unit(s) = default(134ms); // How long to retain local transmission intervals for reception overlap checks.
        bool idealCrossServiceIsolation = default(false); // Ignore interference between different local services when checking reception.
        @class(vdes::VdesTransmissionCoordinator);
        @display("i=maritime/vdes_coordinator");
        @signal[latePriorityConflict]; // Requested and active transmission intervals when a higher-priority request arrived too late.
        @statistic[latePriorityConflicts](source=latePriorityConflict; record=count); // Number of late priority conflicts on this equipment.
}
