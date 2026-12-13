// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.maritime.osg.vdes;

import inet.examples.vdes.VdesHarbor;
import inet.visualizer.osg.scene.VdesOsgVisualizer;

// Observe the existing harbor radios without adding any traffic to the channel.
// Disable the scene for a matched run with the same nodes and applications.
network VdesRoadstead extends VdesHarbor
{
    parameters:
        bool showScene = default(true); // Create the OSG observer on the network canvas.
    submodules:
        visualizer: VdesOsgVisualizer if showScene {
            minX = default(-300m);
            minY = default(-240m);
            extentX = default(600m);
            extentY = default(480m);
            depth = default(20m);
            modelScale = default(1.7);
            eyeX = default(0m);
            eyeY = default(-438m);
            eyeZ = default(102m);
            animationSpeed = default(4);
            trailLength = default(100);
            @display("p=510,35");
        }
}
