// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.underwatercooperation;

import inet.common.SimpleModule;

// Sample vehicle trajectories and separation independently of the controllers.
simple CooperativePositionProbe extends SimpleModule
{
    parameters:
        string firstMobility;
        string secondMobility;
        double sampleInterval @unit(s);
        @class(CooperativePositionProbe);
        @signal[firstX](type=double);
        @signal[firstY](type=double);
        @signal[secondX](type=double);
        @signal[secondY](type=double);
        @signal[separation](type=double);
        @statistic[firstX](source=firstX; unit=m; record=vector);
        @statistic[firstY](source=firstY; unit=m; record=vector);
        @statistic[secondX](source=secondX; unit=m; record=vector);
        @statistic[secondY](source=secondY; unit=m; record=vector);
        @statistic[separation](source=separation; unit=m; record=vector,min);
        @display("i=maritime/maritime_logger");
}
