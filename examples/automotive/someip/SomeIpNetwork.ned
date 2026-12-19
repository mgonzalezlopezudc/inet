//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.examples.automotive.someip;

import inet.common.scenario.ScenarioManager;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.ethernet.Eth100M;
import inet.node.inet.StandardHost;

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
