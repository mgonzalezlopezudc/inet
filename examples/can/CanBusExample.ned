//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.examples.can;

import inet.node.can.CanNode;
import inet.physicallayer.wired.can.CanBus;

//
// Three-ECU automotive CAN bus example supporting Classical CAN, CAN FD,
// CAN XL, error confinement, ISO-TP diagnostics, and SocketCAN PCAP capture.
//
network CanBusExample
{
    submodules:
        bus: CanBus {
            @display("p=350,240");
        }
        powertrainEcu: CanNode {
            @display("p=150,100");
        }
        bodyEcu: CanNode {
            @display("p=350,100");
        }
        diagEcu: CanNode {
            @display("p=550,100");
        }
    connections:
        powertrainEcu.cang[0] <--> bus.port++;
        bodyEcu.cang[0] <--> bus.port++;
        diagEcu.cang[0] <--> bus.port++;
}
