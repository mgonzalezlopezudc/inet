// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.acousticchannels;

import inet.physicallayer.wireless.acoustic.AcousticMultipathMeasurement;

network MultipathComparison extends AcousticChannelComparison
{
    submodules:
        measurement: AcousticMultipathMeasurement {
            radioModule = "^.receiver";
            @display("p=455,80");
        }
}
