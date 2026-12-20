// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acoustic;

import inet.common.Module;
import inet.physicallayer.wireless.common.contract.packetlevel.IBackgroundNoise;

// Isotropic background spectrum in an acoustic reference scenario.
// The analytical spectrum covers 1 to 50 kHz. Source power and absolute
// thresholds must use the same pressure-to-power reference convention.
module AcousticBackgroundNoise extends Module like IBackgroundNoise
{
    parameters:
        double shippingActivity = default(0.5); // Activity factor from zero to one.
        double windSpeed @unit(mps) = default(0mps); // The evaluated range is 0 to 15 m/s.
        string scaleSchedule = default(""); // Time in seconds and nonnegative power multiplier pairs. Empty means constant.
        string noiseSources = default(""); // Groups of x y z halfPowerRadius (metres) and excess power relative to ambient. Sampled at listening start.
        @class(AcousticBackgroundNoise);
        @display("i=maritime/acoustic_noise");
}
