// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.maritimecooperation;

import inet.applications.underwatercooperation.CooperativePositionProbe;
import inet.common.scenario.ScenarioManager;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

network CooperativeVehicles
{
    parameters:
        bool lifecycleScenario = default(false);
        @display("bgb=560,320");
        @figure[water](type=rectangle; pos=0,0; size=560,320; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=60,40;is=s");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=490,40;is=s");
        }
        first: StandardHost {
            @display("p=160,180;i=maritime/auv");
        }
        second: StandardHost {
            @display("p=400,180;i=maritime/auv");
        }
        probe: CooperativePositionProbe {
            firstMobility = "^.first.mobility";
            secondMobility = "^.second.mobility";
            @display("p=280,70");
        }
        scenario: ScenarioManager if lifecycleScenario {
            @display("p=280,35;is=s");
        }
}
