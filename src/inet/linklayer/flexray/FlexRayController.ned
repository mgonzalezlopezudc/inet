//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.flexray;

import inet.common.SimpleModule;

// Owns the FlexRay host interface, buffers, cycle timing and receive decisions.
simple FlexRayController extends SimpleModule
{
    parameters:
        string configurationModule;
        string nodeName;
        string clockModule;
        bool initiallyAwake;
        @class(flexray::FlexRayController);
        @signal[cycleStarted](type=long);
        @signal[staticSlotStarted](type=long);
        @signal[frameAssembled](type=inet::Packet);
        @signal[frameRejected](type=string);
        @signal[hostWriteRejected](type=string);
        @signal[bufferEvent](type=inet::flexray::FlexRayBufferEvent);
        @signal[frameSent](type=inet::Packet);
        @signal[dynamicSlotA](type=long);
        @signal[dynamicSlotB](type=long);
        @signal[dynamicOverrun](type=long);
        @signal[symbolWindowStarted](type=long);
        @signal[networkIdleStarted](type=long);
        @signal[controllerState](type=long);
        @signal[syncMeasured](type=long);
        @signal[syncOverflow](type=long);
        @signal[offsetCorrection](type=long);
        @signal[offsetCorrectionStatus](type=long);
        @signal[rateCorrection](type=long);
        @signal[rateCorrectionStatus](type=long);
        @signal[wakeupResult](type=long);
        @signal[hostCommandRejected](type=string);
        @signal[casSent](type=long);
        @signal[coldstartAttempts](type=long);
        @signal[startupChannel](type=long);
        @signal[startupGrid](type=long);
        @signal[startupAborted](type=long);
        @statistic[cycleStarted](record=vector);
        @statistic[controllerState](record=vector);
        @statistic[dynamicSlotA](record=vector);
        @statistic[dynamicSlotB](record=vector);
        @statistic[offsetCorrection](record=vector?);
        @statistic[offsetCorrectionStatus](record=vector?);
        @statistic[rateCorrection](record=vector?);
        @statistic[rateCorrectionStatus](record=vector?);
        @statistic[syncMeasured](record=vector?);
        @statistic[staticSlotStarted](record=vector?);
    gates:
        input hostIn;
        output hostOut;
        input phyIn[2];
        output phyOut[2];
}
