//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.canapp;

// Generates Classical CAN data frames from a fixed array of payload bytes,
// for example a signal sample encoded from a DBC message definition.
// The array must contain exactly payloadLength integers in the range 0..255.
simple CanDataApp extends CanApp
{
    parameters:
        object payloadBytes; // Ordered wire bytes, e.g. [210, 4, 254, 9].
        rtr = false;
        autoReplyRtr = false;
        useIsoTp = false;
        includeFreshnessCounter = false;
        payloadPattern = "constant";
        dlc = -1;
        @class(CanDataApp);
}
