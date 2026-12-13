// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.visualizer.canvas.scene;

import inet.visualizer.base.MaritimeVisualizerBase;

//
// Orthographic water column on a dedicated 1100 x 740 canvas. The three
// axes are scaled independently. Positions outside the volume are hidden.
// Filters match IMobility module paths in the subject subtree, in the order
// below. Tracks follow mobilityStateChanged notifications.
//
simple MaritimeCanvasVisualizer extends MaritimeVisualizerBase
{
    parameters:
        @class(MaritimeCanvasVisualizer);
        double azimuth @unit(deg) @mutable = default(35deg); // Rotation within the first quadrant, 0 to 90 degrees
}
