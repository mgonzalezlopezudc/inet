//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.can;

//
// Module interface for shared wired Controller Area Network (CAN) bus modules.
//
// Exposes a bidirectional `port[]` gate vector interconnecting ~ICanPhy
// transceivers over a shared wired-AND CAN medium.
//
// @see ~CanBus, ~ICanPhy, ~ICanInterface
//
moduleinterface ICanBus
{
    parameters:
        @display("i=misc/node_vs");
    gates:
        inout port[]; // bidirectional bus port vector connecting attached CAN transceivers
}
