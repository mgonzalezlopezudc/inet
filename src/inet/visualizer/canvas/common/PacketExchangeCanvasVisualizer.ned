//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.canvas.common;

import inet.visualizer.base.PacketExchangeVisualizerBase;
import inet.visualizer.contract.IPacketExchangeVisualizer;

// A ring marks the latest start. Each arrow connects the originating node
// to one matching receiver, using current positions. Only the latest delivery
// per directed pair is drawn. Counters include all matched deliveries.
simple PacketExchangeCanvasVisualizer extends PacketExchangeVisualizerBase like IPacketExchangeVisualizer
{
    parameters:
        string serviceName = default(""); // Empty uses the submitted packet name on arrows
        string lineColor = default("#007f79");
        double lineWidth = default(2.5);
        double bend = default(0.3); // Signed control point offset as a fraction of endpoint separation
        bool displayDelays = default(false);
        bool displayCounters = default(false);
        string panelPosition = default("20 20"); // Canvas x and y
        int panelIndex = default(0); // Column in the row of counters
        @class(PacketExchangeCanvasVisualizer);
}
