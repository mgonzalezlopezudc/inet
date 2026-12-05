//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.can.contract;

import inet.linklayer.contract.IMacProtocol;

//
// Interface for CAN MAC protocol modules.
//
moduleinterface ICanMac extends IMacProtocol
{
    parameters:
        @display("i=block/rxtx");
}
