//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.can;

//
// Interface for shared wired CAN bus modules.
//
moduleinterface ICanBus
{
    parameters:
        @display("i=misc/node_vs");
    gates:
        inout port[];
}
