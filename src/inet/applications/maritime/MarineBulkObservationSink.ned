// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritime;

// Use a dedicated UDP port for the bulk format.
simple MarineBulkObservationSink extends MarineObservationSink
{
    parameters:
        double maximumAge @unit(s) = default(30s); // Age limit measured from the original creation time.
        maxPayloadBytes = 194B;
        numericPayload = false;
        maxBatchItems = 0;
        @class(MarineBulkObservationSink);
        @signal[objectReceived](type=inet::Packet); // Completion of the reassembled bulk object.
}
