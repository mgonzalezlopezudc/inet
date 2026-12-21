// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.vdes;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Submits one VDE service request and records asynchronous results. Paging takes
// precedence over allocated transfer. Otherwise the application sends short data with
// the selected acknowledgement policy. Connect the socket to the service selected by
// satellite.
//
simple VdeTrafficApp extends SimpleModule like IApp
{
    parameters:
        double sendTime @unit(s) = default(-1s); // Absolute time of the first request. Negative selects reception only.
        int requestCount = default(1); // Total for the scheduled train, including a possible partial last burst.
        int burstSize = default(1);
        double requestInterval @unit(s) = default(0s); // Gap within a burst.
        double burstGap @unit(s) = default(0s); // Gap from the last request to the next burst.
        double expiry @unit(s) = default(0s); // Absolute request deadline in simulation time. Zero disables expiry.
        int destinationId = default(0); // Destination station identifier on the VDE service request.
        bool acknowledgment = default(false); // Request an acknowledged short data exchange.
        bool allocated = default(false); // Submit an allocated segment instead of short data.
        bool paging = default(false); // Request satellite paging without an application payload.
        bool satellite = default(false); // Select the satellite VDE service instead of terrestrial VDE.
        int sourceId = default(0); // Source identifier passed to the VDE service. Zero leaves the source unspecified.
        string payload = default(""); // Text to send literally or repeat to fill payloadBytes.
        int payloadBytes = default(-1); // Use -1 for the literal payload length. Otherwise repeat the text to fill this many bytes, or fill with zeros for empty text.
        @class(vdes::ter::VdeTrafficApp);
        @display("i=maritime/vdes_traffic");
    gates:
        input socketIn; // Incoming VDE data and service indications.
        output socketOut; // Data and control requests to the VDE service.
}
