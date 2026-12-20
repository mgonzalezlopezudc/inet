// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.ranging.exchange;

import inet.common.SimpleModule;

// Synthetic displacement, depth and acoustic measurements with configurable errors.
simple UnderwaterNavigationSensor extends SimpleModule
{
    parameters:
        string mobilityModule = default("^.mobility");
        string endpointModule = default("^.endpoint");
        double interval @unit(s) = default(0.25s);
        double velocityNoiseStd @unit(mps) = default(0.12mps);
        double velocityBiasX @unit(mps) = default(0mps);
        double velocityBiasY @unit(mps) = default(0mps);
        double velocityBiasZ @unit(mps) = default(0mps);
        double surfaceZ @unit(m) = default(0m);
        double depthNoiseStd @unit(m) = default(0.3m);
        double depthBias @unit(m) = default(0m);
        double rangeNoiseStd @unit(m) = default(0.3m);
        double rangeBias @unit(m) = default(0m);
        string outlierAnchor = default("");
        double outlierStart @unit(s) = default(0s);
        double outlierEnd @unit(s) = default(0s);
        double outlierOffset @unit(m) = default(0m);
        @class(UnderwaterNavigationSensor);
        @lifecycleSupport;
        @display("i=maritime/nav_sensor");
        @signal[navigationSample](type=inet::NavigationSample); // Borrowed displacement and depth sample.
        @signal[observationGroup](type=inet::SyntheticRangeObservationGroup);
        @signal[truthX](type=double);
        @statistic[truthX](source=truthX;record=vector);
        @signal[truthY](type=double);
        @statistic[truthY](source=truthY;record=vector);
        @signal[truthZ](type=double);
        @statistic[truthZ](source=truthZ;record=vector);
        @signal[deltaX](type=double);
        @statistic[deltaX](source=deltaX;record=vector);
        @signal[deltaY](type=double);
        @statistic[deltaY](source=deltaY;record=vector);
        @signal[deltaZ](type=double);
        @statistic[deltaZ](source=deltaZ;record=vector);
        @signal[depth](type=double);
        @statistic[depth](source=depth;record=vector);
        @signal[rangeRaw](type=double);
        @statistic[rangeRaw](source=rangeRaw;record=vector);
        @signal[rangeMeasured](type=double);
        @statistic[rangeMeasured](source=rangeMeasured;record=vector);
        @signal[rangeValid](type=double);
        @statistic[rangeValid](source=rangeValid;record=vector);
        @signal[rangeStamp](type=double);
        @statistic[rangeStamp](source=rangeStamp;record=vector);
        @signal[rangeAnchor](type=double);
        @statistic[rangeAnchor](source=rangeAnchor;record=vector);
}
