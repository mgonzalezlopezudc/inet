//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.can;

//
// Module interface for Controller Area Network (CAN) physical-layer transceivers.
//
// Connects a CAN MAC controller (`upperLayerIn` and `upperLayerOut`) to a
// shared wired CAN bus (`phys`).
//
// @see ~CanPhy, ~ICanMac, ~ICanBus, ~ICanInterface
//
moduleinterface ICanPhy
{
    parameters:
        @display("i=block/wrxtx");
    gates:
        input upperLayerIn; // input gate from the CAN MAC sublayer
        output upperLayerOut; // output gate to the CAN MAC sublayer
        inout phys; // bidirectional physical connection to the shared CAN bus
}
