// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticimport;

import inet.mobility.single.BonnMotionMobility;

// Plays the validated line owned by a version 2 acoustic dataset.
simple MobileAcousticMobility extends BonnMotionMobility
{
    parameters:
        string channelDataModule; // Path to the shared AcousticChannelData instance for this medium.
        string endpointId; // Dataset identifier of the endpoint whose motion is replayed.
        is3D = default(true);
        nodeId = default(0);
        @class(MobileAcousticMobility);
        @display("i=maritime/ocean_current");
}
