// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritime;

// Pace UDP observations with one outstanding record. Acknowledgments update
// the last confirmed generation time per source. Set a finite maxRecordAge.
//
simple MarineFeedbackGateway extends MarineObservationGateway
{
    parameters:
        double acknowledgmentTimeout @unit(s) = default(1s); // Time to wait after each attempt.
        int maxRetries = default(1); // Additional attempts before releasing the record.
        double minimumDeliveryTime @unit(s) = default(0s); // Suppress attempts with insufficient remaining lifetime.
        int congestionThreshold = default(2); // At this queue depth, prioritize class and confirmed freshness gain per byte.
        int fairnessInterval = default(4); // Every Kth new submission selects the oldest queued record.
        int alarmSource = default(-1); // Source identifier assigned to alarms, or -1 to disable.
        int commandSource = default(-1); // Source identifier assigned to commands, or -1 to disable.
        int bulkSource = default(-1); // Other unassigned sources send telemetry.
        int maxTrackedSources = default(256); // Bound on distinct confirmed sources.
        @class(MarineFeedbackGateway);
}
