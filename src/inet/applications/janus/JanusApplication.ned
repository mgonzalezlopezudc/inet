// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.janus;

import inet.common.SimpleModule;

// Generates and receives logical baseline messages on the JANUS MAC.
simple JanusApplication extends SimpleModule
{
    parameters:
        int classUserId = default(1); // Eight-bit JANUS class user identifier.
        int applicationType = default(0); // Six-bit application code within the selected class.
        int applicationData = default(0); // Unsigned 34-bit baseline application field before any scheduled repeat encoding.
        bool mobilityFlag = default(false); // Set the baseline header flag identifying a mobile transmitter.
        bool announceSingleRepeat = default(false); // Queue one scheduled pair at startTime. Requires singleRepeatService in the MAC.
        string experimentRole @enum("off","sender","sink") = default("off"); // Private one-shot multi-frame exchange. The sender uses applicationData as a unique 16-bit transaction ID.
        bool sendWakeMarker = default(true); // Precede the announcement with a separate baseline in the private experiment.
        int experimentCargo = default(-1); // Unsigned two-byte follow-up value, or -1 to send only the announcement after the optional wake marker.
        double startTime @unit(s) = default(0s); // Simulation time for the first submission.
        double sendInterval @unit(s) = default(5s); // Time between successive application submissions.
        @class(::inet::janus::JanusApplication);
        @display("i=maritime/telemetry_source");
        @signal[baselineReceived](type=inet::Packet); // Baseline JANUS packet presented to the application.
        @signal[experimentAnnouncement](type=long); // Transaction identifier in a received private announcement.
        @signal[experimentDelivery](type=long); // Value delivered within the announced reservation.
        @statistic[experimentAnnouncement](record=count?,vector?);
        @statistic[experimentDelivery](record=count?,vector?);
        @statistic[baselineReceived](source=baselineReceived; record=count); // Baseline JANUS packet presented to the application.
    gates:
        input in; // Received JANUS messages from the MAC.
        output out @labels(push); // Generated baseline messages queued for channel access.
}
