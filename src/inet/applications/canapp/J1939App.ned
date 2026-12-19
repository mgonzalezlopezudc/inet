// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.canapp;

// Single-frame Classical CAN traffic with a J1939 identifier. PDU1 PGNs
// require a zero low byte and use destinationAddress; PDU2 PGNs are global.
simple J1939App extends CanApp
{
    parameters:
        @class(::inet::can::J1939App);
        int priority = default(6);
        int pgn;
        int sourceAddress;
        int destinationAddress = default(255);
        frameFormat = "ceff";
        useIsoTp = false;
}
