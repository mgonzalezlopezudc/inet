// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritimevde;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Receives acknowledged short data from the configured ship.
simple MarineVdeTerReceiver extends SimpleModule like IApp
{
    parameters:
        int shipStationId;
        string udpEgressModule;
        @class(MarineVdeTerReceiver);
        @display("i=block/app");
        @signal[packetReceived](type=inet::Packet);
        @signal[malformed](type=long);
    gates:
        input socketIn;
        output socketOut;
}
