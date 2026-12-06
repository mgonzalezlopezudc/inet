//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.can.filtering;

import inet.physicallayer.wired.can.CanBus;
import inet.node.can.CanNode;

network CanFilteringShowcase
{
    @display("bgb=700,360");
    submodules:
        bus: CanBus {
            @display("p=350,200");
        }
        gatewayEcu: CanNode {
            @display("p=350,80");
        }
        adasEcu: CanNode {
            @display("p=110,300");
        }
        powertrainEcu: CanNode {
            @display("p=270,300");
        }
        infotainmentEcu: CanNode {
            @display("p=430,300");
        }
        legacyEcu: CanNode {
            @display("p=590,300");
        }
    connections:
        gatewayEcu.cang[0] <--> bus.port++;
        adasEcu.cang[0] <--> bus.port++;
        powertrainEcu.cang[0] <--> bus.port++;
        infotainmentEcu.cang[0] <--> bus.port++;
        legacyEcu.cang[0] <--> bus.port++;
}
