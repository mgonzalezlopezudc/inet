//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.wireless.itsg5;

import inet.visualizer.canvas.common.PacketExchangeCanvasVisualizer;
import inet.visualizer.canvas.linklayer.DataLinkCanvasVisualizer;
import inet.visualizer.canvas.physicallayer.PhysicalLinkCanvasVisualizer;

// Optional overlays: forwarding dispatch, successful physical reception, and
// delivery by the MAC to its upper layer. These events need not coincide.
network ItsG5Layers extends ItsG5Road
{
    parameters:
        @figure[key](text="Gold ring  Forward    Olive  PHY    Cyan  MAC");
        @display("bgb=830,490,#edf4f4");
    submodules:
        forwardingVisualizer: PacketExchangeCanvasVisualizer {
            displayExchanges = true;
            startSignal = "geoBroadcastForwarded";
            endSignal = "";
            lineColor = "#d8a100";
            fadeOutTime = 180ms;
            @display("p=145,445;is=vs");
        }
        physicalLinkVisualizer: PhysicalLinkCanvasVisualizer {
            displayLinks = true;
            lineShift = 4;
            fadeOutMode = "simulationTime";
            fadeOutTime = 350ms;
            lineColor = "olive";
            labelColor = "olive";
            labelFormat = "";
            @display("p=415,445;is=vs");
        }
        dataLinkVisualizer: DataLinkCanvasVisualizer {
            displayLinks = true;
            lineShift = 4;
            fadeOutMode = "simulationTime";
            fadeOutTime = 350ms;
            lineColor = "darkcyan";
            labelColor = "darkcyan";
            labelFormat = "";
            @display("p=685,445;is=vs");
        }
}
