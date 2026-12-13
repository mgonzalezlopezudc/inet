// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.underwaterranging;

import inet.applications.ranging.exchange.RuntimeRangePositionEstimator;
import inet.applications.ranging.exchange.SyntheticRangingEndpoint;
import inet.applications.ranging.recording.RuntimeRoutingRecorder;
import inet.applications.ranging.runtime.RuntimeDepthAdapter;
import inet.clock.model.SettableClock;
import inet.common.scenario.ScenarioManager;
import inet.mobility.static.StationaryMobility;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.generic.GenericRadio;

// Estimates its position from acoustic exchanges and can supply the resulting depth to
// the local routing application.
//
module RuntimeRangingRelay extends StandardHost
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

// Replies to the relay's measurement requests using the configured anchor identity and
// clock.
//
module RuntimeRangingAnchor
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

// Compares depth-based forwarding with and without live range estimates. Separate
// acoustic media carry observations and ranging traffic.
//
network RuntimeRouting
{
    parameters:
        bool recordCapture = default(true); // Enable the experiment recorder for event correlation.
    submodules:
        configurator: Ipv4NetworkConfigurator;
        acousticMedium: AcousticRadioMedium;
        rangingMedium: AcousticRadioMedium;
        scenarioManager: ScenarioManager;
        source: StandardHost {
            @display("i=maritime/sensor");
        }
        relay: RuntimeRangingRelay {
            @display("i=maritime/relay");
        }
        sink: StandardHost {
            @display("i=maritime/buoy");
        }
        anchor[4]: RuntimeRangingAnchor {
            @display("i=maritime/anchor");
        }
        recorder: RuntimeRoutingRecorder if recordCapture {
            sourceModule = "^.source.app[0]";
            relayModule = "^.relay.app[0]";
            sinkModule = "^.sink.app[0]";
            estimatorModule = "^.relay.estimator";
            rangingRadioModules = "^.relay.rangingRadio ^.anchor[0].radio ^.anchor[1].radio ^.anchor[2].radio ^.anchor[3].radio";
            ipRadioModules = "^.source.wlan[0].radio ^.relay.wlan[0].radio ^.sink.wlan[0].radio";
        }
}
