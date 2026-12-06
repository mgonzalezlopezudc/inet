//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.can.isotp;

import inet.node.can.CanNode;
import inet.physicallayer.wired.can.CanBus;

network CanIsoTpShowcase
{
    submodules:
        bus: CanBus {
            @display("p=300,240");
        }
        diagTester: CanNode {
            @display("p=120,100");
        }
        engineEcu: CanNode {
            @display("p=300,100");
        }
        busSniffer: CanNode {
            @display("p=480,100");
        }
    connections:
        diagTester.cang[0] <--> bus.port++;
        engineEcu.cang[0] <--> bus.port++;
        busSniffer.cang[0] <--> bus.port++;
}
