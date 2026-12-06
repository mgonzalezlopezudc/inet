//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.can.coexistence;

import inet.physicallayer.wired.can.CanBus;
import inet.node.can.CanNode;

network CanCoexistenceShowcase
{
    @display("bgb=700,360");
    submodules:
        bus: CanBus {
            @display("p=350,210");
        }
        safetyEcu: CanNode {
            @display("p=110,90");
        }
        diagTester: CanNode {
            @display("p=270,90");
        }
        targetEcu: CanNode {
            @display("p=430,90");
        }
        bulkEcu: CanNode {
            @display("p=590,90");
        }
        monitorEcu: CanNode {
            @display("p=350,310");
        }
    connections:
        safetyEcu.cang[0] <--> bus.port++;
        diagTester.cang[0] <--> bus.port++;
        targetEcu.cang[0] <--> bus.port++;
        bulkEcu.cang[0] <--> bus.port++;
        monitorEcu.cang[0] <--> bus.port++;
}
