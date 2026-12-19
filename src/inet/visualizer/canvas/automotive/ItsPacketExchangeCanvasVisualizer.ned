//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.canvas.automotive;

import inet.visualizer.canvas.common.PacketExchangeCanvasVisualizer;
import inet.visualizer.contract.IPacketExchangeVisualizer;

// Facilities-layer deliveries. Each service maintains its own history so
// that frequent awareness messages never displace a warning.
module ItsPacketExchangeCanvasVisualizer like IPacketExchangeVisualizer
{
    parameters:
        string visualizationTargetModule = default("^");
        string visualizationSubjectModule = default("^");
        bool displayExchanges = default(true);
        bool displayIntersectionMessages = default(false);
        bool displayDelays = default(false);
        bool displayCounters = default(true);
        string panelPosition = default("20 20");
        double fadeOutTime @unit(s) = default(450ms);
        *.visualizationTargetModule = default(absPath(this.visualizationTargetModule));
        *.visualizationSubjectModule = default(absPath(this.visualizationSubjectModule));
        *.displayExchanges = default(this.displayExchanges);
        *.displayDelays = default(this.displayDelays);
        *.displayCounters = default(this.displayCounters);
        *.panelPosition = default(this.panelPosition);
        *.fadeOutTime = default(this.fadeOutTime);
        @display("i=block/app");
    submodules:
        cam: PacketExchangeCanvasVisualizer {
            serviceName = "CAM";
            startSignal = "camGenerated";
            endSignal = "camReceived";
            lineColor = default("#007f79");
            bend = default(0.27);
            panelIndex = 0;
            @display("p=100,80");
        }
        denm: PacketExchangeCanvasVisualizer {
            serviceName = "DENM";
            startSignal = "denmSubmitted";
            endSignal = "denmReceived";
            lineColor = default("#d34b16");
            bend = default(0.46);
            panelIndex = 1;
            @display("p=240,80");
        }
        mapem: PacketExchangeCanvasVisualizer if displayIntersectionMessages {
            serviceName = "MAPEM";
            startSignal = "mapemSubmitted";
            endSignal = "mapemReceived";
            lineColor = default("#345fc4");
            bend = default(0.48);
            panelIndex = 2;
            @display("p=380,80");
        }
        spatem: PacketExchangeCanvasVisualizer if displayIntersectionMessages {
            serviceName = "SPATEM";
            startSignal = "spatemSubmitted";
            endSignal = "spatemReceived";
            lineColor = default("#843cb5");
            bend = default(-0.65);
            panelIndex = 3;
            @display("p=520,80");
        }
}
