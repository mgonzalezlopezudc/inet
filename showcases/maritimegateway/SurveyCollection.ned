// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.maritimegateway;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

network SurveyCollection
{
    parameters:
        @display("bgb=300,180");
    submodules:
        configurator: Ipv4NetworkConfigurator;
        radioMedium: AcousticRadioMedium;
        sensor: StandardHost {
            @display("p=50,50");
        }
        survey: StandardHost {
            @display("p=50,50");
        }
}
