//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.applications.contract.IApp;
import inet.applications.dtn.BundleProtocolAgent;
import inet.applications.dtn.BundleUdpCla;
import inet.common.scenario.ScenarioManager;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;

simple BundleScheduledFixtureCla extends BundleUdpCla
{
    parameters:
        @class(::BundleScheduledTest::BundleScheduledFixtureCla);
    gates:
        input fixtureIn;
}

simple BundleScheduledFixtureProbe
{
    parameters:
        int scenario;
        int role;
        @class(::BundleScheduledTest::BundleScheduledFixtureProbe);
    gates:
        output requestOut;
        output registrationOut;
        output rawOut;
        input resultIn;
        input consumerIn;
        input dispositionIn;
}

module BundleScheduledFixtureApp like IApp
{
    parameters:
        int scenario;
        int role;
        int localPort;
        string sourceEid;
        string serviceEid;
    gates:
        input socketIn;
        output socketOut;
    submodules:
        agent: BundleProtocolAgent {
            sourceEid = parent.sourceEid;
            epochOffsetMs = 1000;
            producerIds = "observation";
            localServiceEids = parent.serviceEid;
            udpClaModule = default("^.cla");
        }
        cla: BundleScheduledFixtureCla {
            agentModule = "^.agent";
            localPort = parent.localPort;
        }
        probe: BundleScheduledFixtureProbe {
            scenario = parent.scenario;
            role = parent.role;
        }
    connections:
        socketIn --> cla.socketIn;
        cla.socketOut --> socketOut;
        cla.bundleOut --> agent.bundleIn;
        probe.rawOut --> cla.fixtureIn;
        probe.requestOut --> agent.producerIn++;
        agent.producerOut++ --> probe.resultIn;
        probe.registrationOut --> agent.registrationIn++;
        agent.consumerOut++ --> probe.consumerIn;
        agent.dispositionReportOut --> probe.dispositionIn;
}

network BundleScheduledFixture
{
    parameters:
        double originRelayDelay @unit(s) = default(1ms);
    types:
        channel Wire extends ned.DatarateChannel
        {
            datarate = 1Mbps;
            delay = default(1ms);
        }
    submodules:
        configurator: Ipv4NetworkConfigurator;
        scenarioManager: ScenarioManager;
        origin: StandardHost;
        relay: StandardHost;
        receiver: StandardHost;
    connections:
        origin.pppg$o++ --> Wire { delay = parent.originRelayDelay; } --> relay.pppg$i++;
        origin.pppg$i++ <-- Wire <-- relay.pppg$o++;
        relay.pppg++ <--> Wire <--> receiver.pppg++;
        origin.pppg++ <--> Wire <--> receiver.pppg++;
}
