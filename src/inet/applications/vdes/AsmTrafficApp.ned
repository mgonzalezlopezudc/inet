// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.vdes;

import inet.applications.contract.IApp;
import inet.common.SimpleModule;

// Sends one application-specific message through the ASM service after binding. Use a
// negative send time to receive only. Scheduled access and designated access depend on
// the opportunities configured at the MAC.
//
simple AsmTrafficApp extends SimpleModule like IApp
{
    parameters:
        double sendTime @unit(s) = default(-1s); // Absolute simulation time of the request. A negative value selects reception only.
        int applicationId = default(0); // ASM application identifier carried with the data.
        int priority = default(0); // Priority supplied to the ASM access procedure.
        bool requireDesignatedAccess = default(false); // Require a designated transmission opportunity for the broadcast.
        bool scheduled = default(false); // Use scheduled ASM broadcast access.
        bool coded = default(false); // Request coding for the scheduled broadcast.
        string applicationData = default(""); // Literal application bytes copied from the string.
        @class(vdes::asm_::AsmTrafficApp);
        @display("i=maritime/vdes_traffic");
    gates:
        input socketIn; // Incoming ASM data and service indications.
        output socketOut; // Data and control requests to the ASM service.
}
