// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.ranging.exchange;

import inet.common.SimpleModule;

// Static laboratory position from range measurements in one configured frame.
simple RuntimeRangePositionEstimator extends SimpleModule
{
    parameters:
        string frameId = default("tank"); // Coordinate frame shared by the range producer and estimator.
        string anchorPositions = default(""); // LF-separated referenceId,x,y,z in metres
        string producerModule = default(""); // optional sequential endpoint in the same node
        double maxObservationAge @unit(s) = default(5.5s); // Oldest range sample still usable by the estimator.
        double maxRangeResidual @unit(m) = default(0.1m); // Maximum permitted discrepancy between measured and fitted ranges.
        @class(RuntimeRangePositionEstimator);
        @lifecycleSupport;
        @signal[positionEstimateChanged](type=long); // Revision number of the new estimator result. Query the estimator for status and position.
        @display("i=block/cogwheel");
}
