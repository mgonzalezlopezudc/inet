// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.ais;

import inet.common.SimpleModule;

// Tracks vessels using reports decoded at this station. Freshness follows the last
// usable position, even when a more recent report lacks coordinates. Static reports can
// extend retention without refreshing that position. Set staleAfter, expireAfter
// and retentionTime in nondecreasing order.
//
simple AisVesselTracker extends SimpleModule
{
    parameters:
        string reportingModule = default("^.reporting"); // Path to the local AIS reporting module.
        double staleAfter @unit(s) = default(30s); // Age of the last valid position at which the tracker marks it stale.
        double expireAfter @unit(s) = default(180s); // Position age at which prediction stops and freshness becomes expired.
        double retentionTime @unit(s) = default(1800s); // Remove vessel history after this long without a dynamic or static report.
        string predictionMode @enum("none","constantVelocity") = default("none"); // Optionally extrapolate the last valid fix using reported speed and course.
        double predictionHorizon @unit(s) = default(60s); // Maximum time to extrapolate from the last fix, subject to expiry.
        @class(ais::AisVesselTracker);
        @display("i=maritime/ais_radar");
}
