// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.ranging.exchange;

import inet.common.SimpleModule;

// Static laboratory position from range measurements in one configured frame.
simple RuntimeRangePositionEstimator extends SimpleModule
{
    parameters:
        string frameId = default("tank");
        string anchorPositions = default(""); // LF-separated referenceId,x,y,z in metres
        double maxObservationAge @unit(s) = default(5.5s);
        double maxRangeResidual @unit(m) = default(0.1m);
        @class(RuntimeRangePositionEstimator);
        @lifecycleSupport;
        @display("i=block/cogwheel");
}
