//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.can.arbitration;

import inet.node.can.CanNode;
import inet.physicallayer.wired.can.CanBus;

network CanArbitrationShowcase
{
    submodules:
        bus: CanBus {
            @display("p=380,260");
        }
        brakeEcu: CanNode {
            @display("p=120,100");
        }
        powertrainEcu: CanNode {
            @display("p=290,100");
        }
        bodyEcu: CanNode {
            @display("p=460,100");
        }
        telemetryEcu: CanNode {
            @display("p=630,100");
        }
        monitorEcu: CanNode {
            @display("p=380,380");
        }
    connections:
        brakeEcu.cang[0] <--> bus.port++;
        powertrainEcu.cang[0] <--> bus.port++;
        bodyEcu.cang[0] <--> bus.port++;
        telemetryEcu.cang[0] <--> bus.port++;
        monitorEcu.cang[0] <--> bus.port++;
}
