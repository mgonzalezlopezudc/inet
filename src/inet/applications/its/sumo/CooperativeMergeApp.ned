//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its.sumo;

import inet.common.SimpleModule;

// A yielding vehicle delays its arrival behind a designated merging vehicle
// using that vehicle's received CAMs. Both approaches must run toward increasing
// scene X and be approximately straight up to the configured merge point.
// SUMO retains right-of-way, car-following and lane-changing decisions.
simple CooperativeMergeApp extends SimpleModule
{
    parameters:
        string camModule = default("^.cam");
        string positionModule = default("^.position");
        string mobilityModule = default("^.mobility");
        string managerModule = default("^.^.sumoManager");
        bool cooperate = default(false); // Observe only unless explicitly enabled.
        int peerStationId; // Station on the converging approach.
        double mergeX @unit(m);
        double mergeY @unit(m);
        double targetGap @unit(s) = default(2s); // Desired separation of front-bumper arrivals.
        double maxCamAge @unit(s) = default(500ms); // Expire from generation, independently of receipt.
        @class(CooperativeMergeApp);
        @signal[mergeTarget](type=double); // Target in m/s, or -1 on withdrawal.
        @signal[mergeCrossing](type=simtime_t); // First SUMO sample at or beyond mergeX.
        @signal[mergeApproachSpeed](type=double); // Measured speed before crossing.
        @signal[mergeCamAge](type=simtime_t); // Age of a fresh CAM from the selected peer.
        @statistic[mergeTarget](record=vector,count);
        @statistic[mergeCrossing](unit=s; record=last);
        @statistic[mergeApproachSpeed](unit=mps; record=vector,min);
        @statistic[mergeCamAge](unit=s; record=vector,count);
}
