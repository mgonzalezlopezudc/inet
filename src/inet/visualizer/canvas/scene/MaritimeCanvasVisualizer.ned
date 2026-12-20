// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.visualizer.canvas.scene;

import inet.visualizer.base.MaritimeVisualizerBase;

//
// Orthographic water column on a dedicated 1100 x 740 canvas. The three
// axes are scaled independently. Positions outside the volume are hidden.
// Filters match IMobility module paths in the subject subtree, in the order
// below. Tracks follow mobilityStateChanged notifications.
//
// The optional exchange overlay connects tracked network nodes with a
// mobility submodule. In application mode packetSent and packetReceived
// must refer to the same packet tree. In radio mode each transmission
// can have several error-free receptions, including overheard frames.
//
simple MaritimeCanvasVisualizer extends MaritimeVisualizerBase
{
    parameters:
        @class(MaritimeCanvasVisualizer);
        double azimuth @unit(deg) @mutable = default(35deg); // Rotation within the first quadrant, 0 to 90 degrees
        string title = default("Ocean survey"); // Heading above the water column
        bool surfaceView = default(false); // Project the whole volume onto the sea surface and omit depth cues
        string exchangeMode @enum("none","application","radio") = default("none"); // Observe application packets or individual radio frames
        string moduleFilter = default(exchangeMode == "application" ? "**.app[*]" : "**"); // Full path pattern for both emitting modules
        double fadeOutTime @unit(s) = default(3s); // Persistence of each sender pulse and reception arrow
        int maxSubmissions = default(512); // Recent sends retained for matching, independent of fading
        int maxExchanges = default(12); // Maximum number of directed paths displayed at once
        @display("i=maritime/canvas_visualizer");
}
