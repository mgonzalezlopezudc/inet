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
    types:
        // Wired path between bundle nodes with 1 Mbps capacity and 1 ms propagation delay.
        channel Wire extends ned.DatarateChannel
        {
            datarate = 1Mbps;
            delay = 1ms;
        }
    submodules:
        configurator: Ipv4NetworkConfigurator;
        acousticMedium: ImportedAcousticRadioMedium;
        rangingMedium: AcousticRadioMedium;
        scenarioManager: ScenarioManager;
        source: StandardHost {
            @display("i=maritime/sensor");
        }
        relay: ScheduledRangingRelay {
            @display("i=maritime/relay");
        }
        sink: ScheduledSurfaceHost {
            @display("i=maritime/buoy");
        }
        anchor[4]: ScheduledRangingAnchor {
            @display("i=maritime/anchor");
        }
        dtnRelay: ScheduledBundleRelay {
            @display("i=maritime/relay");
        }
        shore: ScheduledBundleShore {
            @display("i=maritime/shore");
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
        }
    connections:
        sink.pppg++ <--> Wire <--> dtnRelay.pppg++;
        dtnRelay.pppg++ <--> Wire <--> shore.pppg++;
}
