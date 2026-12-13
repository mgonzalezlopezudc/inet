// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.maritime;

// Sends one configured object as paced v1 observation segments.
simple MarineBulkObservationSource extends MarineObservationSource
{
    parameters:
        string objectPayload; // Contents of the object to split across observation records.
        int objectId = default(0); // Identifier shared by all segments of the object.
        payload = "";
        recordCount = 0;
        sampleTrace = "";
        maxBatchItems = 0;
        maxPayloadBytes = 194B;
        @class(MarineBulkObservationSource);
}
