// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.opticalradio;

import inet.physicallayer.wireless.generic.GenericReceiver;

// Tests band compatibility and received optical power against the configured
// sensitivity. Beam orientation and water extinction affect the power delivered to the
// receiver.
//
module OpticalReceiver extends GenericReceiver
{
    parameters:
        double sensitivity @unit(W); // Minimum received signal power for decoding.
        @class(OpticalReceiver);
        @display("i=maritime/optical_rx");
}
