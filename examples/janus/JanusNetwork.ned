// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.janus;

import inet.node.janus.JanusNode;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.visualizer.contract.IIntegratedVisualizer;

// Places a configurable set of JANUS nodes on one acoustic medium. Configure the node
// applications and positions to vary offered load and propagation delay.
//
network JanusNetwork
{
    parameters:
        int numNodes = default(2); // Number of peers sharing the acoustic medium.
        @display("bgb=680,420,#e1f1f8");
    submodules:
        radioMedium: AcousticRadioMedium {
            @display("p=80,60");
        }
        visualizer: <default(firstAvailableOrEmpty("IntegratedCanvasVisualizer"))> like IIntegratedVisualizer if typename != "" {
            @display("p=200,60");
        }
        node[numNodes]: JanusNode {
            @display("i=maritime/sensor");
        }
}
