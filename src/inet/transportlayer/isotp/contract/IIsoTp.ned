//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.transportlayer.isotp.contract;

import inet.protocolelement.contract.IProtocolLayer;

//
// Interface for ISO 15765-2 (ISO-TP) transport protocol modules over CAN.
//
moduleinterface IIsoTp extends IProtocolLayer
{
    parameters:
        @display("i=block/transport");
}
