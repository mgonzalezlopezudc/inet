// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritime;

// Use a dedicated UDP port for the bulk format.
simple MarineBulkObservationSink extends MarineObservationSink
{
    parameters:
        double maximumAge @unit(s) = default(30s);
        maxPayloadBytes = 194B;
        numericPayload = false;
        maxBatchItems = 0;
        @class(MarineBulkObservationSink);
        @signal[objectReceived](type=inet::Packet);
}
