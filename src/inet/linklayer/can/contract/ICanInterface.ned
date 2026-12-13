//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.can.contract;

import inet.linklayer.contract.INetworkInterface;

//
// Module interface for Controller Area Network (CAN) network interfaces.
//
// Extends ~INetworkInterface with upper-layer packet gates and a bidirectional
// `phys` gate for attachment to a shared wired CAN bus (~ICanBus).
//
// @see ~CanInterface, ~ICanMac, ~ICanPhy, ~ICanBus
//
moduleinterface ICanInterface extends INetworkInterface
{
    parameters:
        @display("i=block/ifcard");
    gates:
        input upperLayerIn; // input gate for outgoing packets from upper layers
        output upperLayerOut; // output gate delivering received CAN frames to upper layers
        inout phys; // bidirectional physical connection to the shared CAN bus
}
