//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.can;

import inet.common.SimpleModule;

//
// Thin CAN transceiver PHY bridging CanMac and CanBus. Owns nominal/FD/XL
// bitrates, bit-stuffing duration mode, and optional fault injection.
//
simple CanPhy extends SimpleModule like ICanPhy
{
    parameters:
        @class(CanPhy);
        @display("i=block/wrxtx");
        double nominalBitrate @unit(bps) = default(500kbps);
        double fdDataBitrate @unit(bps) = default(2Mbps);
        double xlDataBitrate @unit(bps) = default(10Mbps);
        string stuffingMode @enum("exact","average","worst-case","none") = default("exact");
        double bitErrorRate = default(0);            // random per-frame error injection probability (C5)
        string errorFrameSchedule = default("");     // comma-separated 1-based TX frame indices to corrupt (C5)
    gates:
        input upperLayerIn;
        output upperLayerOut;
        inout phys;
}
