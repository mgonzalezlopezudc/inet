// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.visualizer.osg.scene;

// Renders the ship and shore stations of VdesHarbor. A pulsing ring marks
// a transmission. An arc marks a completed radio reception without a bit
// error, including overheard frames. It does not imply application delivery.
// Both effects persist for a short display interval in simulation time.
simple VdesOsgVisualizer extends MaritimeOsgVisualizer
{
    parameters:
        @class(VdesOsgVisualizer);
        vesselFilter = default("**.ship[*].mobility");
        sensorFilter = default("**.shore.mobility");
        radioMediumModule = "";
        string service @enum("all","AIS","ASM","VDE-TER") = default("all"); // Select which radio events to draw.
        double persistence @unit(s) = default(4s); // How long a radio event remains visible.
        bool displayLegend = default(true); // Show the cumulative transmission count by service in the lower left.
}
