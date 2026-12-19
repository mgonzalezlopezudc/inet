//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.automotive.gateway;

import inet.applications.flexray.FlexRayDemoApp;

// Routes eight-byte base-format Classical CAN data frames to FlexRay,
// Ethernet or both. Each CAN ID can have one route. For example,
// `<routes><route canId="0x100" slot="3" channels="A" ethernet="true"/></routes>`.
// Omitting the slot disables FlexRay, and omitting ethernet disables Ethernet.
// FlexRay buffers have a repetition of one and offset zero. Writes replace
// earlier values until the slot starts. The FIFO models serial processing
// before any output is written. An outage drops only new arrivals.
simple CanGateway extends FlexRayDemoApp
{
    parameters:
        xml routes = default(xml("<routes/>")); // Empty selects the single legacy route to channel A and Ethernet.
        int canId = default(256); // Legacy input identifier.
        int gatewaySlot = default(3); // Legacy output slot.
        double processingTime @unit(s) = default(0s); // Service time per admitted frame. Zero forwards immediately.
        int capacity = default(-1); // Frames in service and waiting. -1 is unlimited. Reject new arrivals when full.
        double outageStart @unit(s) = default(-1s); // Inclusive start of an optional gateway outage.
        double outageEnd @unit(s) = default(-1s); // Exclusive end of the optional outage.
        @class(::inet::automotive::CanGateway);
        // The four gateway outcome signals carry the original CAN input packet in details.
        @signal[gatewayForwarded](type=long);
        @signal[gatewayRejected](type=long);
        @signal[gatewayOutageDropped](type=long);
        @signal[gatewayOverflowDropped](type=long);
        @signal[gatewayIngressDelay](type=simtime_t);
        @signal[gatewayResidenceTime](type=simtime_t);
        @statistic[gatewayForwarded](record=count);
        @statistic[gatewayRejected](record=count);
        @statistic[gatewayOutageDropped](record=count,vector);
        @statistic[gatewayOverflowDropped](record=count,vector);
        @statistic[gatewayIngressDelay](record=vector);
        @statistic[gatewayResidenceTime](record=vector);
    gates:
        input canIn;
        output canOut;
        output ethernetOut;
}
