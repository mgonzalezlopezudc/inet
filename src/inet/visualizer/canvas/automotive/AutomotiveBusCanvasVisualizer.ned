// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.visualizer.canvas.automotive;

import inet.visualizer.base.VisualizerBase;
import inet.visualizer.contract.IAutomotiveBusVisualizer;

// Passive display of bus events emitted by the selected part of the network.
simple AutomotiveBusCanvasVisualizer extends VisualizerBase like IAutomotiveBusVisualizer
{
    parameters:
        bool displayBus = default(false);
        string busType = default("CAN"); // CAN, LIN or FlexRay
        string moduleFilter = default("**"); // pattern matched against the source module's full path
        string panelPosition = default("20 20"); // canvas x and y coordinates
        @class(AutomotiveBusCanvasVisualizer);
}
