// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticimport;

import inet.mobility.single.BonnMotionMobility;

// Plays the validated line owned by a version 2 acoustic dataset.
simple MobileAcousticMobility extends BonnMotionMobility
{
    parameters:
        string channelDataModule;
        string endpointId;
        is3D = default(true);
        nodeId = default(0);
        @class(MobileAcousticMobility);
}
