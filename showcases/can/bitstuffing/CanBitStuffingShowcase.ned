//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.can.bitstuffing;

import inet.physicallayer.wired.can.CanBus;
import inet.node.can.CanNode;

network CanBitStuffingShowcase
{
    @display("bgb=560,300");
    submodules:
        bus: CanBus {
            @display("p=280,200");
        }
        txEcu: CanNode {
            @display("p=150,90");
        }
        rxEcu: CanNode {
            @display("p=410,90");
        }
    connections:
        txEcu.cang[0] <--> bus.port++;
        rxEcu.cang[0] <--> bus.port++;
}
