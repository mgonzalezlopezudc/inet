//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.can;

//
// Interface for CAN physical-layer transceiver modules.
//
moduleinterface ICanPhy
{
    parameters:
        @display("i=block/wrxtx");
    gates:
        input upperLayerIn;
        output upperLayerOut;
        inout phys;
}
