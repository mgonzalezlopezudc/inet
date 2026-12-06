//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.can.rtroneshot;

import inet.physicallayer.wired.can.CanBus;
import inet.node.can.CanNode;

network CanRtrOneShotShowcase
{
    @display("bgb=650,360");
    submodules:
        bus: CanBus {
            @display("p=325,210");
        }
        masterEcu: CanNode {
            @display("p=125,90");
        }
        sensorEcu: CanNode {
            @display("p=325,90");
        }
        highPrioEcu: CanNode {
            @display("p=525,90");
        }
        monitorEcu: CanNode {
            @display("p=325,310");
        }
    connections:
        masterEcu.cang[0] <--> bus.port++;
        sensorEcu.cang[0] <--> bus.port++;
        highPrioEcu.cang[0] <--> bus.port++;
        monitorEcu.cang[0] <--> bus.port++;
}
