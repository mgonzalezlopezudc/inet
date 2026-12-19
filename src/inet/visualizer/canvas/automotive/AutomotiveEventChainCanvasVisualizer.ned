//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.visualizer.canvas.automotive;

import inet.visualizer.base.VisualizerBase;
import inet.visualizer.contract.IAutomotiveEventChainVisualizer;

// Tracks the latest multi-event brake command on a domain-controller path.
// The triggering DENM is identified by its tree, and the snapshot by its
// generation millisecond and serial. Speed is an independent observation.
simple AutomotiveEventChainCanvasVisualizer extends VisualizerBase like IAutomotiveEventChainVisualizer
{
    parameters:
        bool displayEventChain = default(false);
        string panelPosition = default("20 120"); // Top left, in canvas coordinates
        string frontDenmModule = default(".front.denm"); // Paths resolved from visualizationSubjectModule
        string rearDenmModule = default(".rear.denm");
        string commandModule = default(".onboard.source.app[0]");
        string ecuModule = default(".onboard.gateway.ecu");
        string gatewayModule = default(".onboard.gateway.host");
        string actuatorModule = default(".onboard.peer[1].host");
        string monitorModule = default(".onboard.receiver.sink");
        string mobilityModule = default(".rear.mobility");
        @class(AutomotiveEventChainCanvasVisualizer);
}
