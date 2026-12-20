// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acoustic;

import inet.common.SimpleModule;

// Observe packet indications without changing reception decisions.
simple AcousticMultipathMeasurement extends SimpleModule
{
    parameters:
        string radioModule;
        @class(AcousticMultipathMeasurement);
        @signal[peakSnir](type=double);
        @signal[meanSnir](type=double);
        @signal[decoded](type=bool);
        @statistic[peakSnir](source=peakSnir; record=vector);
        @statistic[meanSnir](source=meanSnir; record=vector);
        @statistic[decoded](source=decoded; record=vector);
        @display("i=maritime/maritime_logger");
}
