//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.can.contract;

import inet.linklayer.contract.IMacProtocol;

//
// Module interface for Controller Area Network (CAN) MAC protocol controllers.
//
// Extends ~IMacProtocol for CAN MAC implementations (such as ~CanMac) operating
// between an upper transmit queue or dispatcher and an ~ICanPhy transceiver.
//
// @see ~CanMac, ~ICanInterface, ~ICanPhy
//
moduleinterface ICanMac extends IMacProtocol
{
    parameters:
        @display("i=block/rxtx");
}
