//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.dtncollection;

import inet.applications.contract.IApp;
import inet.applications.dtn.BundleExampleEndpoint;
import inet.applications.dtn.BundleProtocolAgent;
import inet.applications.dtn.BundleUdpCla;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;

module DtnCollectionApp like IApp
{
    parameters:
        string role @enum("produce","consume","idle");
        string sourceEid;
        string serviceEid;
        string peers;
        string routes;
        string contacts;
        int localPort;
        int lifetimeMs = default(40000);
    gates:
        input socketIn;
        output socketOut;
    submodules:
        agent: BundleProtocolAgent {
            sourceEid = parent.sourceEid;
            epochOffsetMs = 1000;
            producerIds = "sample";
            localServiceEids = parent.serviceEid;
            udpClaModule = "^.cla";
        }
        cla: BundleUdpCla {
            agentModule = "^.agent";
            peers = parent.peers;
            routes = parent.routes;
            contacts = parent.contacts;
            localPort = parent.localPort;
        }
        endpoint: BundleExampleEndpoint {
            role = parent.role;
            lifetimeMs = parent.lifetimeMs;
        }
    connections:
        socketIn --> cla.socketIn;
        cla.socketOut --> socketOut;
        cla.bundleOut --> agent.bundleIn;
        endpoint.requestOut --> agent.producerIn++;
        agent.producerOut++ --> endpoint.resultIn;
        endpoint.registrationOut --> agent.registrationIn++;
        agent.consumerOut++ --> endpoint.consumerIn;
}

network DtnCollection
{
    types:
        channel Wire extends ned.DatarateChannel
        {
            datarate = 1Mbps;
            delay = 1ms;
        }
    submodules:
        configurator: Ipv4NetworkConfigurator;
        sensor: StandardHost {
            @display("p=100,180");
        }
        relay: StandardHost {
            @display("p=300,180");
        }
        receiver: StandardHost {
            @display("p=500,180");
        }
    connections:
        sensor.pppg++ <--> Wire <--> relay.pppg++;
        relay.pppg++ <--> Wire <--> receiver.pppg++;
}
