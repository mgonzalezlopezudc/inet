// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.automotive.platform;

import inet.showcases.wireless.itsg5.ItsG5LoadStation;

// Competing 802.11p broadcasts contribute to the profile 1 busy ratio.
// The separate noise source inherited from WirelessBraking affects reception.
network AdaptiveBraking extends WirelessBraking
{
    submodules:
        competitor: ItsG5LoadStation {
            mobility.initFromDisplayString = false;
            mobility.initialX = 85m;
            mobility.initialY = 25m;
            mobility.initialZ = 0m;
            wlan.dccEnabled = false;
        }
}
