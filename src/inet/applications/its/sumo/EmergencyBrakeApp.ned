//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its.sumo;

import inet.common.SimpleModule;

// Scripted electronic brake engagement on one live vehicle. Broadcasts
// dangerousSituation99/emergencyElectronicBrakeEngaged and releases the
// local SUMO target at the end of the event.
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
        @class(EmergencyBrakeApp);
        @signal[brakeEngaged](type=long);
        @statistic[brakeEngaged](record=vector);
}
