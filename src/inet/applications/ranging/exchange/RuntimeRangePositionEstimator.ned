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
        bool motionCompensation = default(false); // Compensate non-simultaneous anchor ranges using local dead-reckoned displacement.
        string mobilityModule = default(""); // Same-node IMobility source for motion compensation or dead-reckoning fusion.
        bool deadReckoningFusion = default(false); // Propagate valid fixes forward with dead reckoning and blend incoming acoustic fixes.
        double drFusionAlpha = default(1.0); // Complementary fusion weight in (0, 1] placed on each new acoustic fix.
        double drVelocityBiasX @unit(mps) = default(0mps); // Optional constant dead-reckoning velocity drift along X.
        double drVelocityBiasY @unit(mps) = default(0mps); // Optional constant dead-reckoning velocity drift along Y.
        double drVelocityBiasZ @unit(mps) = default(0mps); // Optional constant dead-reckoning velocity drift along Z.
        @class(RuntimeRangePositionEstimator);
        @lifecycleSupport;
        @signal[positionEstimateChanged](type=long); // Revision number of the new estimator result. Query the estimator for status and position.
        @display("i=maritime/position_fusion");
}
