// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.ranging;

import inet.common.SimpleModule;

// Replays a validated static laboratory trace. One signal supplies all
// observations at a timestamp, including explicitly unavailable readings.
simple SyntheticRangeReplay extends SimpleModule
{
    parameters:
        string frameId; // Coordinate frame shared by the range producer and estimator.
        object referenceIds; // Identifiers of the permitted reference anchors in the trace.
        xml trace; // rangeTrace XML with increasing group timeNs and observation fields referenceId, valueM and valid.
        @class(SyntheticRangeReplay);
        @display("i=maritime/acoustic_ranging");
        @signal[observationGroup](type=inet::SyntheticRangeObservationGroup); // Ranges from one observation time and coordinate frame, borrowed during the callback.
        @statistic[observationGroups](source=observationGroup; record=count); // Number of groups replayed. Each group can contain several anchor readings.
}
