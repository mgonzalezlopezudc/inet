//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its.sumo;

import inet.common.SimpleModule;

// Scripted electronic brake engagement on one live vehicle. Broadcasts
// dangerousSituation99/emergencyElectronicBrakeEngaged and releases the
// local SUMO target at the end of the event.
// For a known pair following the sender along a straight road, optionally
// estimate the time left for the follower to start braking from received
// CAMs. Missing or stale reports leave the ordinary congestion rule in place.
simple EmergencyBrakeApp extends SimpleModule
{
    parameters:
        string mobilityModule = default("^.mobility");
        string denmModule = default("^.denm");
        string positionModule = default("^.position");
        double brakeTime @unit(s);
        int duration @unit(s) = default(1s);
        double cancelAfter @unit(s) = default(0s); // End braking and cancel the warning early, or 0 for expiry.
        int radius @unit(m) = default(250m);
        bool broadcast = default(true);
        double repetitionInterval @unit(s) = default(0s); // Time between DENM submissions. Zero sends only the initial warning.
        double repetitionDuration @unit(s) = default(0s); // Exclusive repetition window from brake onset, bounded by validity.
        int maxSubmissions = default(0); // Active warnings including the initial submission. Zero leaves the duration limit unchanged.
        string congestionSourceModule = default(""); // Optional ItsG5Dcc module sampled once at brake onset.
        double congestionThreshold = default(0.2); // Effective busy fraction at or above which to use congestedRepetitionInterval.
        double congestedRepetitionInterval @unit(s) = default(repetitionInterval); // Zero suppresses repeats under congestion.
        string riskCamModule = default(""); // Optional sender-side CamService observing the following pair.
        int leaderId = default(-1); // Station immediately ahead of the endangered follower.
        int followerId = default(-1); // Station whose stopping margin is estimated.
        double maxCamAge @unit(s) = default(500ms);
        double leaderLength @unit(m) = default(5m);
        double assumedLeaderDeceleration @unit(mps2) = default(8.5mps2);
        double assumedFollowerDeceleration @unit(mps2) = default(5.5mps2);
        double urgentTime @unit(s) = default(50ms); // At or below this estimated braking delay budget, use the base interval even under congestion.
        double relaxedRepetitionInterval @unit(s) = default(repetitionInterval); // Nonurgent pair on an uncongested channel.
        // Optional calibrated intervals for remaining radio time after onboard processing.
        // Entry i starts at i * deadlineStep. Clamp to the first and last entries.
        string deadlineIntervals = default(""); // Space-separated times, e.g. "15ms 15ms 30ms".
        string congestedDeadlineIntervals = default(""); // Same number of entries under congestion.
        bool useLocalBusyRatioForDeadline = default(false); // Select the busy table if either the effective or local ratio reaches the threshold.
        double deadlineStep @unit(s) = default(10ms);
        double processingAllowance @unit(s) = default(0s);
        @class(EmergencyBrakeApp);
        @signal[brakeEngaged](type=long);
        @statistic[brakeEngaged](record=vector);
}
