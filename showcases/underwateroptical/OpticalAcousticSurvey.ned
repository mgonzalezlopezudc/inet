// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.underwateroptical;

import inet.examples.underwateroptical.OpticalSurvey;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

network OpticalAcousticSurvey extends OpticalSurvey
{
    submodules:
        acousticMedium: AcousticRadioMedium {
            @display("p=270,140");
        }
}
