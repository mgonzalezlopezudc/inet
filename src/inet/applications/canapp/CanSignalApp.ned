//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.canapp;

//
// Samples physical values at each ~CanApp release and decodes matching
// received data frames. Bit positions are ordered from the least to the
// most significant raw bit. The physical value is raw * factor + offset.
// The DBC and LDF helpers in python/inet/automotive produce this layout.
//
// A nonempty signalValues map overrides the timed samples until cleared.
// Set sendCount to zero to use the module only as a receiver.
//
simple CanSignalApp extends CanApp
{
    parameters:
        object signalLayout; // Array of {name, bits, signedValue, factor, offset}, with 1 to 32 bits per field.
        object signalValues @mutable = default({}); // Complete map of field names to physical values, sampled on release.
        object signalUpdates = default([]); // Ordered array of {time, values} maps, with absolute simulation times.
        rtr = false;
        autoReplyRtr = false;
        useIsoTp = false;
        includeFreshnessCounter = false;
        payloadPattern = "constant";
        dlc = -1;
        @class(CanSignalApp);
        @signal[signalReceived*](type=double); // One signal per field, named signalReceived followed by the field name.
}
