//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its.sumo;

import inet.common.SimpleModule;

// Straight-road constant-time-headway controller. Each fresh CAM supplies
// predecessor speed and position. SUMO enforces acceleration and safe gaps.
simple CooperativeCruiseControl extends SimpleModule
{
    parameters:
        string mobilityModule = default("^.mobility");
        string positionModule = default("^.position");
        string camModule = default("^.cam");
        int predecessorId;
        double headway @unit(s) = default(1.5s);
        double standstillDistance @unit(m) = default(7m); // Includes predecessor length (front to front).
        double correctionTime @unit(s) = default(2s);
        double speedCeiling @unit(mps) = default(15mps);
        double maxCamAge @unit(s) = default(600ms);
        @class(CooperativeCruiseControl);
        @signal[spacingError](type=double);
        @signal[cruiseTarget](type=double);
        @statistic[spacingError](unit=m; record=vector); // Observed minus desired spacing.
        @statistic[cruiseTarget](unit=mps; record=vector,count); // -1 when control returns to SUMO.
}
