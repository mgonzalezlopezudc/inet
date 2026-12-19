// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.canapp;

import inet.applications.contract.IApp;

// One ReadDataByIdentifier request or a fixed-value responder over ISO-TP.
// Use one application per node; rxCanId and txCanId describe opposite directions.
simple UdsReadDataApp like IApp
{
    parameters:
        @class(::inet::can::UdsReadDataApp);
        @display("i=block/app");
        bool server = default(false);
        int txCanId;
        int rxCanId;
        int dataIdentifier = default(0xF190);
        int valueByte = default(0);
        double requestTime @unit(s) = default(1s);
        @signal[packetSent](type=inet::Packet);
        @signal[packetReceived](type=inet::Packet);
    gates:
        input socketIn;
        output socketOut;
}
