//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.can.contract;

import inet.linklayer.contract.INetworkInterface;

//
// Interface for CAN network interface modules.
//
moduleinterface ICanInterface extends INetworkInterface
{
    parameters:
        @display("i=block/ifcard");
    gates:
        input upperLayerIn;
        output upperLayerOut;
        inout phys;
}
