// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.underwaterranging;

import inet.applications.ranging.exchange.SyntheticRangingEndpoint;
import inet.applications.ranging.exchange.UnderwaterNavigationSensor;
import inet.applications.ranging.exchange.UnderwaterPositionFusion;
import inet.clock.model.SettableClock;
import inet.common.scenario.ScenarioManager;
import inet.mobility.single.BonnMotionMobility;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.generic.GenericRadio;

module FusionVehicle
{
    parameters:
        @networkNode;
    submodules:
        mobility: BonnMotionMobility;
        clock: SettableClock;
        radio: GenericRadio {
            antenna.mobilityModule = "^.^.mobility";
        }
        endpoint: SyntheticRangingEndpoint {
            initiator = true;
            acquisitionMode = "sequential";
            timestampAtMidpoint = true;
        }
        sensor: UnderwaterNavigationSensor;
        fusion: UnderwaterPositionFusion;
    connections allowunconnected:
        endpoint.radioOut --> radio.upperLayerIn;
        radio.upperLayerOut --> endpoint.radioIn;
}

network AcousticFusionStudy
{
    parameters:
        @display("bgb=600,400");
    submodules:
        radioMedium: AcousticRadioMedium;
        scenarioManager: ScenarioManager;
        vehicle: FusionVehicle {
            @display("p=300,210;i=maritime/auv");
        }
        anchor[4]: RuntimeRangingAnchor {
            @display("p=100,100,m,2,400,200;i=maritime/anchor");
        }
}
