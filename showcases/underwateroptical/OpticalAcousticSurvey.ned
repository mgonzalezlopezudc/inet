// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.underwateroptical;

import inet.examples.underwateroptical.OpticalSurvey;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

// Adds an acoustic path to the optical survey so the source can select between two
// underwater interfaces.
//
network OpticalAcousticSurvey extends OpticalSurvey
{
    parameters:
        @display("bgb=580,320");
        @figure[sky](type=rectangle; pos=0,0; size=580,60; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[waterUpper](type=rectangle; pos=0,60; size=580,145; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterLower](type=rectangle; pos=0,205; size=580,115; fillColor=#84c0e3; lineOpacity=0; zIndex=-3);
        @figure[surfaceLine](type=line; points=0,60,580,60; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
        @figure[opticalCone](type=polygon; points=180,132,375,186,335,256; fillColor=#28d0c2; fillOpacity=0.28; lineColor=#00776f; lineStyle=dashed; lineWidth=1.5; zIndex=-2);
        @figure[coneLabel](type=text; pos=292,162; text="Optical beam cone"; color=#005c55; zIndex=-1);
        *.mobility.updateDisplayString = false;
    submodules:
        acousticMedium: AcousticRadioMedium {
            @display("p=505,30;is=s");
        }
}
