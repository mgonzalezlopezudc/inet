// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.underwaterranging;

import inet.applications.ranging.exchange.SyntheticRangingEndpoint;
import inet.applications.ranging.exchange.UnderwaterNavigationSensor;
import inet.applications.ranging.exchange.UnderwaterPositionFusion;
import inet.applications.ranging.exchange.UnderwaterWaypointController;
import inet.clock.model.SettableClock;
import inet.common.scenario.ScenarioManager;
import inet.mobility.contract.IMobility;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;
import inet.physicallayer.wireless.generic.GenericRadio;

module FusionVehicle
{
    parameters:
        bool enableWaypointController = default(false);
        @networkNode;
        @display("i=maritime/auv");
    submodules:
        mobility: <default("BonnMotionMobility")> like IMobility;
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
        controller: UnderwaterWaypointController if enableWaypointController;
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
