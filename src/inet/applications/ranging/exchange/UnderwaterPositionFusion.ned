// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.ranging.exchange;

import inet.common.SimpleModule;

// Extended Kalman filter with bounded replay of delayed acoustic measurements.
simple UnderwaterPositionFusion extends SimpleModule
{
    parameters:
        string sensorModule = default("^.sensor");
        string frameId = default("tank");
        string anchorPositions; // LF-separated referenceId,x,y,z in metres.
        bool useMotion = default(true);
        bool useDepth = default(true);
        bool useRanges = default(true);
        bool estimateRangeBias = default(true);
        double initialX @unit(m);
        double initialY @unit(m);
        double initialZ @unit(m);
        double initialPositionStd @unit(m) = default(2m);
        double initialVelocityBiasStd @unit(mps) = default(0.3mps);
        double initialRangeBiasStd @unit(m) = default(1m);
        double velocityNoiseStd @unit(mps) = default(0.12mps);
        double depthNoiseStd @unit(m) = default(0.3m);
        double rangeNoiseStd @unit(m) = default(0.3m);
        double velocityBiasWalkStd = default(0.005); // (m/s)/sqrt(s)
        double rangeBiasWalkStd = default(0.005); // m/sqrt(s)
        double unmodeledMotionStd = default(0.8); // m/sqrt(s), when motion measurements are unavailable.
        double surfaceZ @unit(m) = default(0m);
        double maxPlatformSpeed @unit(mps) = default(1.5mps);
        double innovationGate = default(16); // Squared normalized innovation; zero disables gating.
        double maxRangeAge @unit(s) = default(4s);
        int maxHistorySamples = default(512);
        @class(UnderwaterPositionFusion);
        @lifecycleSupport;
        @display("i=maritime/position_fusion");
        @signal[positionEstimate](type=inet::FusedPositionEstimate); // Borrowed atomic position and uncertainty snapshot.
        @signal[rangeBiasVariance](type=double);
        @statistic[rangeBiasVariance](source=rangeBiasVariance;record=vector);
        @signal[covXRangeBias](type=double);
        @statistic[covXRangeBias](source=covXRangeBias;record=vector);
        @signal[covYRangeBias](type=double);
        @statistic[covYRangeBias](source=covYRangeBias;record=vector);
        @signal[covZRangeBias](type=double);
        @statistic[covZRangeBias](source=covZRangeBias;record=vector);
        @signal[positionUncertainty](type=double); // Root of the position covariance trace in metres.
        @statistic[positionUncertainty](source=positionUncertainty;record=vector);
        @signal[estimateX](type=double);
        @statistic[estimateX](source=estimateX;record=vector);
        @signal[estimateY](type=double);
        @statistic[estimateY](source=estimateY;record=vector);
        @signal[estimateZ](type=double);
        @statistic[estimateZ](source=estimateZ;record=vector);
        @signal[biasX](type=double);
        @statistic[biasX](source=biasX;record=vector);
        @signal[biasY](type=double);
        @statistic[biasY](source=biasY;record=vector);
        @signal[biasZ](type=double);
        @statistic[biasZ](source=biasZ;record=vector);
        @signal[rangeBiasEstimate](type=double);
        @statistic[rangeBiasEstimate](source=rangeBiasEstimate;record=vector);
        @signal[sigmaX](type=double);
        @statistic[sigmaX](source=sigmaX;record=vector);
        @signal[sigmaY](type=double);
        @statistic[sigmaY](source=sigmaY;record=vector);
        @signal[sigmaZ](type=double);
        @statistic[sigmaZ](source=sigmaZ;record=vector);
        @signal[covXY](type=double);
        @statistic[covXY](source=covXY;record=vector);
        @signal[covXZ](type=double);
        @statistic[covXZ](source=covXZ;record=vector);
        @signal[covYZ](type=double);
        @statistic[covYZ](source=covYZ;record=vector);
        @signal[rangeAccepted](type=double);
        @statistic[rangeAccepted](source=rangeAccepted;record=vector);
        @signal[rangeInnovation](type=double);
        @statistic[rangeInnovation](source=rangeInnovation;record=vector);
        @signal[rangeNis](type=double);
        @statistic[rangeNis](source=rangeNis;record=vector);
        @signal[rangeAge](type=double);
        @statistic[rangeAge](source=rangeAge;record=vector);
        @signal[rangeDiscarded](type=double);
        @statistic[rangeDiscarded](source=rangeDiscarded;record=vector);
}
