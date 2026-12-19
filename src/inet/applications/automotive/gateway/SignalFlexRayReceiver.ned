//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.automotive.gateway;

import inet.applications.flexray.FlexRayDemoApp;

// Observes the same eight data bytes as the Ethernet gateway monitor
// in a configured FlexRay static slot, retaining repeated samples.
simple SignalFlexRayReceiver extends FlexRayDemoApp
{
    parameters:
        int gatewaySlot = default(3); // Slot carrying the forwarded CAN samples on channel A.
        @class(::inet::automotive::SignalFlexRayReceiver);
        @signal[signalFrameReceived](type=inet::Packet); // Complete slot payload, including static padding.
        @statistic[signalFrameReceived](record=count);
}
