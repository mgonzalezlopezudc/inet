// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.ais;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Sends one AIS Message 8 after the local socket binds and listens for binary
// broadcasts. Set sendTime below zero for a receive-only application. A local completion
// records the MAC outcome, not reception at another station.
//
simple AisBinaryBroadcastApp extends SimpleModule like IApp
{
    parameters:
        double sendTime @unit(s) = default(-1s); // Absolute simulation time. A negative value selects reception only.
        string applicationData = default(""); // Literal application bytes copied from the string.
        @class(ais::AisBinaryBroadcastApp);
        @display("i=maritime/ais_transponder");
    gates:
        input socketIn; // Incoming AIS data and service indications.
        output socketOut; // Data and control requests to the AIS service.
}
