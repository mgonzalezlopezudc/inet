//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its;

import inet.common.SimpleModule;

// A CAM-based heuristic for stationary vehicles. A new stationary-vehicle
// DENM is generated after continuous low-speed observations and at most once
// per station and validity interval. A queue candidate can require multiple
// nearby stopped stations. This heuristic does not determine lane or cause.
simple CamStoppedVehicleDetector extends SimpleModule
{
    parameters:
        string camModule = default("^.cam");
        string denmModule = default("^.denm");
        string positionModule = default("^.position");
        double minimumStoppedTime @unit(s) = default(3s);
        double observationTimeout @unit(s) = default(2s);
        int minimumStoppedVehicles = default(1); // Count the reporting station itself.
        double groupRadius @unit(m) = default(25m); // Search radius around the reporting station.
        int speedThreshold = default(50); // CAM speed units of 0.01 m/s.
        int validity @unit(s) = default(30s); // DENM validity in seconds.
        int radius @unit(m) = default(500m); // GeoBroadcast radius in metres.
        @class(CamStoppedVehicleDetector);
        @signal[nearbyStoppedVehicles](type=long); // Number of fresh, sustained stops near each qualified CAM.
        @statistic[nearbyStoppedVehicles](record=vector,max);
}
