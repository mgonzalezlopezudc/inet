//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.examples.automotive.someip;

import inet.common.scenario.ScenarioManager;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.Eth100M;
import inet.node.inet.StandardHost;
import inet.visualizer.canvas.integrated.IntegratedCanvasVisualizer;

network SomeIpNetwork
{
    parameters:
        bool restartClient = default(false);
    submodules:
        scenarioManager: ScenarioManager if restartClient {
            @display("p=360,70");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=100,70");
        }
        client: StandardHost {
            @display("p=100,180;i=automotive/realistic/client");
        }
        server: StandardHost {
            @display("p=360,180;i=automotive/realistic/server");
        }
    connections:
        client.ethg++ <--> Eth100M <--> server.ethg++;
}

network SomeIpExchange extends SomeIpNetwork
{
    parameters:
        @display("bgb=600,390,#edf4f4");
        @figure[title](type=text; pos=26,16; text="SOME/IP   /   Ethernet service calls"; color=#17344a; font=Sans,15,bold);
        @figure[key](type=text; pos=26,49; text="Teal curves   UDP socket delivery         Orange lines   Ethernet activity"; color=#17344a; font=Sans,10);
    submodules:
        visualizer: IntegratedCanvasVisualizer { @display("p=502,100;is=vs"); }
}
