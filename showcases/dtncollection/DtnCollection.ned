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

// Connects a local bundle endpoint to a protocol agent and a UDP convergence layer. The
// endpoint role selects production, consumption or relay-only operation.
//
module DtnCollectionApp like IApp
{
    parameters:
        string role @enum("produce","consume","idle"); // Produce or consume a record, or leave the endpoint idle for relay operation.
        string sourceEid; // Local bundle source endpoint identifier.
        string serviceEid; // Endpoint registered for bundle delivery.
        string peers; // Space-separated peer address, UDP port and path MTU triples.
        string routes; // Destination endpoint and zero-based peer index pairs.
        string contacts; // Peer index, opening time and closing time triples in decimal seconds.
        int localPort; // UDP port bound by the convergence layer.
        int lifetimeMs = default(40000); // Lifetime in milliseconds from bundle creation.
    gates:
        input socketIn; // Incoming UDP datagrams and service indications.
        output socketOut; // Outgoing UDP datagrams and socket requests.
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

// Forwards records from a sensor through a bundle relay to a receiver. Contacts on
// successive hops can occur at different times.
//
network DtnCollection
{
    types:
        // Wired path between bundle nodes with 1 Mbps capacity and 1 ms propagation delay.
        channel Wire extends ned.DatarateChannel
        {
            datarate = 1Mbps;
            delay = 1ms;
        }
    submodules:
        configurator: Ipv4NetworkConfigurator;
        sensor: StandardHost {
            @display("p=100,180;i=maritime/sensor");
        }
        relay: StandardHost {
            @display("p=300,180;i=maritime/relay");
        }
        receiver: StandardHost {
            @display("p=500,180;i=maritime/shore");
        }
    connections:
        sensor.pppg++ <--> Wire <--> relay.pppg++;
        relay.pppg++ <--> Wire <--> receiver.pppg++;
}
