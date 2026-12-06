//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.can.errorconfinement;

import inet.node.can.CanNode;
import inet.physicallayer.wired.can.CanBus;

network CanErrorConfinementShowcase
{
    submodules:
        bus: CanBus {
            @display("p=300,240");
        }
        faultyEcu: CanNode {
            @display("p=120,100");
        }
        healthyEcu: CanNode {
            @display("p=300,100");
        }
        observerEcu: CanNode {
            @display("p=480,100");
        }
    connections:
        faultyEcu.cang[0] <--> bus.port++;
        healthyEcu.cang[0] <--> bus.port++;
        observerEcu.cang[0] <--> bus.port++;
}
