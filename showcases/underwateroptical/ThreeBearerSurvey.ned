// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.underwateroptical;

import inet.physicallayer.wireless.common.medium.RadioMedium;

network ThreeBearerSurvey extends OpticalAcousticSurvey
{
    submodules:
        inductionMedium: RadioMedium {
            signalAnalogRepresentation = "dimensional";
            pathLoss.typename = "InductionPathLoss";
            @display("p=395,65;is=s");
        }
}
