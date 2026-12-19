// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.visualizer.osg.scene;

// Renders the ship and shore stations of VdesRoadstead. A pulsing ring marks
// a transmission. A directed arc with a midpoint arrowhead marks a completed
// radio reception; VDE-TER data arcs arch higher and brighter than control
// arcs, overheard unicast VDE-TER receptions are dimmed, and corrupted
// receptions are shown in coral-red. Endpoints track moving contacts and
// effects persist for a short display interval in simulation time.
simple VdesOsgVisualizer extends MaritimeOsgVisualizer
{
    parameters:
        @class(VdesOsgVisualizer);
        vesselFilter = default("**.ship[*].mobility");
        sensorFilter = default("**.shore.mobility");
        radioMediumModule = "";
        string service @enum("all","AIS","ASM","VDE-TER","VDE-SAT") = default("all"); // Select which radio events to draw.
        double persistence @unit(s) = default(4s); // How long a radio event remains visible.
        bool displayLegend = default(true); // Show the cumulative transmission count by service in the lower left.
        bool displayErrors = default(true); // Draw receptions with bit errors in coral-red instead of hiding them.
        bool displayOverheard = default(true); // Draw overheard unicast VDE-TER receptions dimly instead of hiding them.
        displayTicker = default(true); // Show recent VDES message events in the lower left.
}
