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
        @display("bgb=460,300;i=block/app");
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
            @display("p=260,150;i=block/control");
        }
        cla: BundleUdpCla {
            agentModule = "^.agent";
            peers = parent.peers;
            routes = parent.routes;
            contacts = parent.contacts;
            localPort = parent.localPort;
            @display("p=390,150;i=block/layer");
        }
        endpoint: BundleExampleEndpoint {
            role = parent.role;
            lifetimeMs = parent.lifetimeMs;
            @display("p=120,150;i=block/app");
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
    parameters:
        @display("bgb=640,300");
        @figure[ocean](type=rectangle; pos=0,0; size=430,300; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[shoreLand](type=rectangle; pos=430,0; size=210,300; fillColor=#e2e6ea; lineOpacity=0; zIndex=-3);
        @figure[coastline](type=line; points=430,0,430,300; lineColor=#7f98ab; lineWidth=2; zIndex=-2);
        @figure[seaLabel](type=text; pos=18,16; text="Offshore / Disconnected Sea"; color=#103550; zIndex=-1);
        @figure[shoreLabel](type=text; pos=448,272; text="Shore Station"; color=#103550; zIndex=-1);
        @figure[c1Label](type=text; pos=210,142; anchor=s; text="Contact 1 (5–10 s)"; color=#0e455f; zIndex=-1);
        @figure[c2Label](type=text; pos=425,142; anchor=s; text="Contact 2 (25–30 s)"; color=#0e455f; zIndex=-1);
    types:
        // Wired path between bundle nodes with 1 Mbps capacity and 1 ms propagation delay.
        channel Wire extends ned.DatarateChannel
        {
            datarate = 1Mbps;
            delay = 1ms;
        }
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=575,56;is=s");
        }
        sensor: StandardHost {
            @display("p=110,175;i=maritime/sensor");
        }
        relay: StandardHost {
            @display("p=315,175;i=maritime/asv");
        }
        receiver: StandardHost {
            @display("p=535,175;i=maritime/shore");
        }
    connections:
        sensor.pppg++ <--> Wire <--> relay.pppg++;
        relay.pppg++ <--> Wire <--> receiver.pppg++;
}
