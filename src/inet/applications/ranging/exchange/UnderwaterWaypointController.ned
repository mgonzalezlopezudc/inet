// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.ranging.exchange;

import inet.common.SimpleModule;

// Closed-loop waypoint guidance from fused navigation estimates.
simple UnderwaterWaypointController extends SimpleModule
{
    parameters:
        string mobilityModule = default("^.mobility");
        string fusionModule = default("^.fusion");
        string frameId = default("tank");
        object waypoints; // Flat array of Cartesian x, y, z waypoint triples in metres.
        bool useUncertainty = default(true); // Gate motion and add a position uncertainty margin to waypoint acceptance.
        double holdThreshold @unit(m) = default(0.85m);
        double resumeThreshold @unit(m) = default(0.55m);
        double arrivalTolerance @unit(m) = default(1.1m);
        double arrivalUncertaintyMultiplier = default(1.5); // Multiplier of root covariance trace for arrival decisions.
        double maxCommandDistance @unit(m) = default(1m); // Upper bound on an individual relative movement command.
        double maxEstimateAge @unit(s) = default(0.75s);
        @class(UnderwaterWaypointController);
        @lifecycleSupport;
        @display("i=maritime/waypoint_helm");
        @signal[navigationState](type=long); // 0 waiting for estimate, 1 uncertainty hold, 2 navigating, 3 complete, 4 stopped.
        @statistic[navigationState](source=navigationState;record=vector);
        @signal[decisionWaypoint](type=long);
        @statistic[decisionWaypoint](source=decisionWaypoint;record=vector);
        @signal[estimatedDistance](type=double);
        @statistic[estimatedDistance](source=estimatedDistance;record=vector);
        @signal[arrivalMargin](type=double);
        @statistic[arrivalMargin](source=arrivalMargin;record=vector);
        @signal[completedWaypoint](type=long); // Zero-based waypoint index.
        @statistic[completedWaypoint](source=completedWaypoint;record=vector);
        @signal[commandX](type=double);
        @statistic[commandX](source=commandX;record=vector);
        @signal[commandY](type=double);
        @statistic[commandY](source=commandY;record=vector);
        @signal[commandZ](type=double);
        @statistic[commandZ](source=commandZ;record=vector);
}
