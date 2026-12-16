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
        @display("bgb=640,380");
        @figure[sky](type=rectangle; pos=0,0; size=640,74; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[waterUpper](type=rectangle; pos=0,74; size=640,146; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterDeep](type=rectangle; pos=0,220; size=640,160; fillColor=#7ebce0; lineOpacity=0; zIndex=-3);
        @figure[surfaceLine](type=line; points=0,74,640,74; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
        @figure[surfaceLabel](type=text; pos=14,80; text="Surface (Z = 0 m)"; color=#103550; zIndex=-1);
        *.mobility.updateDisplayString = false;
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=65,36;is=s");
        }
        acousticMedium: AcousticRadioMedium {
            @display("p=485,36;is=s");
        }
        rangingMedium: AcousticRadioMedium {
            @display("p=575,36;is=s");
        }
        scenarioManager: ScenarioManager {
            @display("p=160,36;is=s");
        }
        source: StandardHost {
            @display("p=320,330;i=maritime/sensor");
        }
        relay: RuntimeRangingRelay {
            @display("p=320,205;i=maritime/relay");
        }
        sink: StandardHost {
            @display("p=320,74;i=maritime/buoy");
        }
        anchor[4]: RuntimeRangingAnchor {
            @display("p=150,145,m,2,340,130;i=maritime/anchor");
        }
        recorder: RuntimeRoutingRecorder if recordCapture {
            sourceModule = "^.source.app[0]";
            relayModule = "^.relay.app[0]";
            sinkModule = "^.sink.app[0]";
            estimatorModule = "^.relay.estimator";
            rangingRadioModules = "^.relay.rangingRadio ^.anchor[0].radio ^.anchor[1].radio ^.anchor[2].radio ^.anchor[3].radio";
            ipRadioModules = "^.source.wlan[0].radio ^.relay.wlan[0].radio ^.sink.wlan[0].radio";
            @display("p=575,335;is=s");
        }
}
