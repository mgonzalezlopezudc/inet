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

module RuntimeRangingRelay extends StandardHost
{
    parameters:
        bool liveDepth = default(false);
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

module RuntimeRangingAnchor
{
    parameters:
        int anchorId;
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

network RuntimeRouting
{
    parameters:
        bool recordCapture = default(true);
    submodules:
        configurator: Ipv4NetworkConfigurator;
        acousticMedium: AcousticRadioMedium;
        rangingMedium: AcousticRadioMedium;
        scenarioManager: ScenarioManager;
        source: StandardHost;
        relay: RuntimeRangingRelay;
        sink: StandardHost;
        anchor[4]: RuntimeRangingAnchor;
        recorder: RuntimeRoutingRecorder if recordCapture {
            sourceModule = "^.source.app[0]";
            relayModule = "^.relay.app[0]";
            sinkModule = "^.sink.app[0]";
            estimatorModule = "^.relay.estimator";
            rangingRadioModules = "^.relay.rangingRadio ^.anchor[0].radio ^.anchor[1].radio ^.anchor[2].radio ^.anchor[3].radio";
            ipRadioModules = "^.source.wlan[0].radio ^.relay.wlan[0].radio ^.sink.wlan[0].radio";
        }
}
