// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticthreshold;

import inet.common.SimpleModule;

// Generate one measured report per completed forward reception.
// Drop reports while the dedicated reverse transmitter is busy.
simple AcousticFeedbackSource extends SimpleModule
{
    parameters:
        string dataReceiver;
        string dataTransmitter;
        string returnTransmitter;
        @class(AcousticFeedbackSource);
        @signal[dataDecoded](type=bool);
        @signal[reportSent](type=long);
        @signal[reportDropped](type=long);
        @statistic[dataDecoded](source=dataDecoded; record=vector);
        @statistic[reportSent](source=reportSent; record=count,vector);
        @statistic[reportDropped](source=reportDropped; record=count,vector);
        @display("i=maritime/delivery_feedback");
    gates:
        output out;
}
