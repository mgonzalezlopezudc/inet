// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.visualizer.base;

//
// Tracks mobility notifications in a rectangular volume below surfaceZ.
// The first matching IMobility module path filter selects the contact role.
//
simple MaritimeVisualizerBase extends VisualizerBase
{
    parameters:
        @class(-);
        string vesselFilter = default("**.vessel[*].mobility");
        string buoyFilter = default("**.buoy[*].mobility");
        string vehicleFilter = default("**.vehicle[*].mobility");
        string sensorFilter = default("**.sensor[*].mobility");
        double minX @unit(m) = default(0m);
        double minY @unit(m) = default(0m);
        double extentX @unit(m) = default(300m);
        double extentY @unit(m) = default(300m);
        double surfaceZ @unit(m) = default(0m);
        double depth @unit(m) = default(120m);
        int trailLength = default(500); // Maximum position samples per track, zero disables trails
        double animationSpeed = default(1); // Simulation seconds per animation second, zero leaves speed unchanged
        @display("i=maritime/canvas_visualizer");
}
