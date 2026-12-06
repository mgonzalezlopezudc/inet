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
        @class(flexray::FlexRayController);
        @signal[cycleStarted](type=long);
        @signal[staticSlotStarted](type=long);
        @signal[frameAssembled](type=inet::Packet);
        @signal[frameRejected](type=string);
        @signal[hostWriteRejected](type=string);
        @signal[frameSent](type=inet::Packet);
    gates:
        input hostIn;
        output hostOut;
        input phyIn[2];
        output phyOut[2];
}
