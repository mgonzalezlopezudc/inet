//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.can;

import inet.common.SimpleModule;

//
// Event-driven shared wired CAN bus implementing ISO 11898-1:2024 non-destructive
// CSMA/CR priority arbitration, wired-AND ACK aggregation, and Error/Overload
// frame superposition without per-bit simulation events.
//
simple CanBus extends SimpleModule like ICanBus
{
    parameters:
        @class(CanBus);
        @display("i=misc/node_vs");
        double arbitrationWindow @unit(s) = default(0s); // <= half nominal bit time; folded into T_frame
        double nominalBitrate @unit(bps) = default(500kbps);
        @signal[packetReceived](type=cPacket);
        @statistic[packetReceived](title="bus frames"; source=packetReceived; record=count; interpolationmode=none);
    gates:
        inout port[];
}
