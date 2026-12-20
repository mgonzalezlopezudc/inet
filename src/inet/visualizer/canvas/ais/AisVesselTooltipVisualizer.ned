// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.visualizer.canvas.ais;

import inet.common.SimpleModule;

// Shows each vessel's current motion beside its last position report at a receiver.
simple AisVesselTooltipVisualizer extends SimpleModule
{
    parameters:
        string vesselModuleVector; // Name of the vessel vector whose tooltips are updated.
        string receiverReportingModule; // Path to the receiver's reporting module supplying observed reports.
        string trackerModule = default(""); // Optional tracker supplying position freshness and prediction.
        @class(AisVesselTooltipVisualizer);
        @display("i=maritime/canvas_visualizer");
}
