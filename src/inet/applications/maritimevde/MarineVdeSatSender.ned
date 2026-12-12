// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Sends one allocated uplink request per admitted observation identity.
simple MarineVdeSatSender extends SimpleModule like IApp
{
    parameters:
        int destinationId;
        int maxPayloadBytes @unit(B) = default(194B);
        int maxTrackedRecords = default(16);
        double maximumAge @unit(s);
        double stopOperationTimeout @unit(s) = default(2s);
        @class(MarineVdeSatSender);
        @lifecycleSupport;
        @signal[packetSent](type=inet::Packet);
    gates:
        input socketIn;
        output socketOut;
        input localIn @directIn;
}
