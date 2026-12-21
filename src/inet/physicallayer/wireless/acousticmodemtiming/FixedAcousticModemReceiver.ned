// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticmodemtiming;

import inet.physicallayer.wireless.acousticthreshold.AcousticReceiver;

// Threshold receiver for headerless fixed-modem service units.
module FixedAcousticModemReceiver extends AcousticReceiver
{
    parameters:
        @class(FixedAcousticModemReceiver);
        @display("i=maritime/acoustic_rx");
}
