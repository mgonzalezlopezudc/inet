// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Validates the allocated segment and forwards it over a modeled ground feed.
simple MarineVdeSatReceiver extends SimpleModule like IApp
{
    parameters:
        int vesselId;
        int destinationId;
        int maxPayloadBytes @unit(B) = default(194B);
        double maximumAge @unit(s);
        double stopOperationTimeout @unit(s) = default(2s);
        @class(MarineVdeSatReceiver);
        @lifecycleSupport;
        @signal[packetReceived](type=inet::Packet);
    gates:
        input socketIn;
        output socketOut;
        output groundOut;
}
