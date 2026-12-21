// SPDX-License-Identifier: LGPL-3.0-or-later
package inet.applications.maritimedtn;

// Experimental reverse notification over explicitly connected links.
simple MarineDeliveryFeedback
{
    parameters:
        string role; // origin, relay, or endpoint
        string agentModule = default(""); // Origin only
        int sourceId = default(0); // Endpoint only
        int firstSourceId = default(42); // Relay output 0
        int secondSourceId = default(202); // Relay output 1
        double maxAge @unit(s) = default(150s);
        @class(MarineDeliveryFeedback);
        @display("i=maritime/delivery_feedback");
    gates:
        input in @loose;
        output out[] @loose;
}
