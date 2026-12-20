// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.scheduledobservation;

import inet.physicallayer.wireless.acousticimport.ImportedAcousticRadioMedium;

import inet.applications.ranging.exchange.RuntimeRangePositionEstimator;
import inet.applications.ranging.exchange.SyntheticRangingEndpoint;
import inet.applications.ranging.runtime.RuntimeDepthAdapter;
import inet.applications.maritimedbrrecording.ScheduledObservationRecorder;
import inet.applications.dtn.BundleProtocolAgent;
import inet.clock.model.SettableClock;
import inet.common.scenario.ScenarioManager;
import inet.mobility.static.StationaryMobility;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.generic.GenericRadio;
import inet.linklayer.vdes.ter.VdeTerMac;

// Combines a routing relay with a ranging endpoint and estimator. Enable live depth to
// feed the local solution into depth-based forwarding.
//
module ScheduledRangingRelay extends StandardHost
{
    parameters:
        bool liveDepth = default(false); // Supply depth from the local position estimator through the adapter.
    submodules:
        clock: SettableClock;
        rangingRadio: GenericRadio {
            antenna.mobilityModule = "^.^.mobility";
        }
        endpoint: SyntheticRangingEndpoint {
            initiator = true;
            acquisitionMode = "sequential";
            estimatorModule = "^.estimator";
        }
        estimator: RuntimeRangePositionEstimator {
            producerModule = "^.endpoint";
        }
        adapter: RuntimeDepthAdapter if liveDepth {
            estimatorModule = "^.estimator";
            forwarderModule = "^.app[0]";
        }
    connections allowunconnected:
        endpoint.radioOut --> rangingRadio.upperLayerIn;
        rangingRadio.upperLayerOut --> endpoint.radioIn;
}

// Provides a fixed reference for the relay's acoustic ranging exchange on the dedicated
// ranging medium.
//
module ScheduledRangingAnchor
{
    parameters:
        int anchorId; // Responder identifier used to associate replies with this anchor.
        @networkNode;
        @display("i=maritime/anchor");
    submodules:
        mobility: StationaryMobility;
        clock: SettableClock;
        radio: GenericRadio {
            antenna.mobilityModule = "^.^.mobility";
        }
        endpoint: SyntheticRangingEndpoint {
            responderId = parent.anchorId;
        }
    connections allowunconnected:
        endpoint.radioOut --> radio.upperLayerIn;
        radio.upperLayerOut --> endpoint.radioIn;
}

// Connects local underwater delivery to an observation gateway with a bundle agent and
// terrestrial VDE service gates.
//
module ScheduledSurfaceHost extends StandardHost
{
    parameters:
        numApps = 4;
    submodules:
        agent: BundleProtocolAgent;
        ter: VdeTerMac;
    connections allowunconnected:
        app[0].observationOut --> app[1].observationIn;
        app[2].dtnRequestOut --> agent.producerIn++;
        agent.producerOut++ --> app[2].dtnResultIn;
        app[3].bundleOut --> agent.bundleIn;
        app[2].vdeSocketOut --> ter.appIn;
        ter.appOut --> app[2].vdeSocketIn;
}

// Stores received bundles for forwarding over a later contact.
//
module ScheduledBundleRelay extends StandardHost
{
    parameters:
        numApps = 1;
    submodules:
        agent: BundleProtocolAgent;
    connections:
        app[0].bundleOut --> agent.bundleIn;
}

// Registers the shore observation sink with the local bundle agent for final delivery.
//
module ScheduledBundleShore extends StandardHost
{
    parameters:
        numApps = 2;
    submodules:
        agent: BundleProtocolAgent;
    connections:
        app[0].bundleOut --> agent.bundleIn;
        app[1].registrationOut --> agent.registrationIn++;
        agent.consumerOut++ --> app[1].bundleIn;
}

// Traces a sensor record through underwater forwarding, a surface gateway and scheduled
// bundle contacts to shore. A separate medium carries the relay's ranging exchanges.
//
network ScheduledObservation
{
    parameters:
        @display("bgb=760,420");
        @figure[sky](type=rectangle; pos=0,0; size=760,104; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[waterUpper](type=rectangle; pos=0,104; size=535,156; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterDeep](type=rectangle; pos=0,260; size=535,160; fillColor=#7ebce0; lineOpacity=0; zIndex=-3);
        @figure[shoreLand](type=rectangle; pos=535,104; size=225,316; fillColor=#e2e6ea; lineOpacity=0; zIndex=-3);
        @figure[surfaceLine](type=line; points=0,104,535,104; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
        @figure[coastLine](type=line; points=535,104,535,420; lineColor=#7f98ab; lineWidth=2; zIndex=-2);
        @figure[seaLabel](type=text; pos=14,112; text="Underwater DBR + Ranging"; color=#103550; zIndex=-1);
        @figure[shoreLabel](type=text; pos=550,112; text="Shore"; color=#103550; zIndex=-1);
        *.mobility.updateDisplayString = false;
    types:
        // Wired path between bundle nodes with 1 Mbps capacity and 1 ms propagation delay.
        channel Wire extends ned.DatarateChannel
        {
            datarate = 1Mbps;
            delay = 1ms;
        }
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=60,42;is=s");
        }
        acousticMedium: ImportedAcousticRadioMedium {
            @display("p=165,42;is=s");
        }
        rangingMedium: AcousticRadioMedium {
            @display("p=275,42;is=s");
        }
        scenarioManager: ScenarioManager {
            @display("p=685,42;is=s");
        }
        source: StandardHost {
            @display("p=110,355;i=maritime/sensor");
        }
        relay: ScheduledRangingRelay {
            @display("p=235,245;i=maritime/relay");
        }
        sink: ScheduledSurfaceHost {
            @display("p=345,104;i=maritime/buoy");
        }
        anchor[4]: ScheduledRangingAnchor {
            @display("p=395,215,m,2,85,110;i=maritime/anchor");
        }
        dtnRelay: ScheduledBundleRelay {
            @display("p=465,104;i=maritime/asv");
        }
        shore: ScheduledBundleShore {
            @display("p=650,175;i=maritime/shore");
        }
        recorder: ScheduledObservationRecorder {
            sourceModule = "^.source.app[0]";
            relayModule = "^.relay.app[0]";
            surfaceModule = "^.sink.app[0]";
            gatewayModule = "^.sink.app[2]";
            surfaceClaModule = "^.sink.app[3]";
            relayClaModule = "^.dtnRelay.app[0]";
            shoreClaModule = "^.shore.app[0]";
            shoreSinkModule = "^.shore.app[1]";
            estimatorModule = "^.relay.estimator";
            @display("p=650,350;is=s");
        }
    connections:
        sink.pppg++ <--> Wire <--> dtnRelay.pppg++;
        dtnRelay.pppg++ <--> Wire <--> shore.pppg++;
}
