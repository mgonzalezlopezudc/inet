//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.flexray;

import inet.common.SimpleModule;

// Digital activity for one FlexRay channel driven by the node's local oscillator.
simple FlexRayPhy extends SimpleModule
{
    parameters:
        string channelName @enum("A", "B");
        string clockModule;
        @class(::inet::flexray::FlexRayPhy);
        @signal[wireTransmissionStarted](type=cPacket);
        @signal[wireTransmissionEnded](type=long);
        @signal[wireReceptionStarted](type=cPacket);
        @signal[wireReceptionUpdated](type=cPacket);
        @signal[packetReceivedFromLower](type=inet::Packet);
        @signal[channelIdle](type=simtime_t);
    gates:
        input controllerIn;
        output controllerOut;
        inout wire;
}
