// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.opticalradio;

import inet.physicallayer.wireless.generic.GenericReceiver;

module OpticalReceiver extends GenericReceiver
{
    parameters:
        double sensitivity @unit(W);
        @class(OpticalReceiver);
}
