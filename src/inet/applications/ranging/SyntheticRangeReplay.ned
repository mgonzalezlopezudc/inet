// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.ranging;

import inet.common.SimpleModule;

// Replays a validated static laboratory trace. One signal supplies all
// observations at a timestamp, including explicitly unavailable readings.
simple SyntheticRangeReplay extends SimpleModule
{
    parameters:
        string frameId;
        object referenceIds;
        xml trace;
        @class(SyntheticRangeReplay);
        @signal[observationGroup](type=inet::SyntheticRangeObservationGroup);
        @statistic[observationGroups](source=observationGroup; record=count);
}
