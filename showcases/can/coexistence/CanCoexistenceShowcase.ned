//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.can.coexistence;

import inet.node.can.CanNode;
import inet.physicallayer.wired.can.CanBus;

network CanCoexistenceShowcase
{
    @display("bgb=720,320,#f8fafc");
    @figure[footerBg](type=rectangle; pos=0,276; size=720,44; fillColor=#1e293b; lineColor=#1e293b);
    @figure[footerTitle](type=text; pos=18,284; text="Mixed-Workload Coexistence & Non-Preemptive Blocking"; font=Sans,11,bold; color=#f8fafc);
    @figure[footerSub](type=text; pos=18,301; text="Safety Control (0x080, 1 ms) vs. ISO-TP Diagnostics & CAN XL Bulk (2048 B)"; font=Sans,8; color=#94a3b8);
    @figure[termLeft](type=rectangle; pos=66,162; size=32,16; fillColor=#e2e8f0; lineColor=#475569; cornerRadius=3);
    @figure[termLeftText](type=text; pos=82,170; anchor=c; text="120 Ω"; font=Sans,7,bold; color=#334155);
    @figure[termRight](type=rectangle; pos=622,162; size=32,16; fillColor=#e2e8f0; lineColor=#475569; cornerRadius=3);
    @figure[termRightText](type=text; pos=638,170; anchor=c; text="120 Ω"; font=Sans,7,bold; color=#334155);
    submodules:
        bus: CanBus {
            @display("p=360,170;b=520,10,rect,#334155,#0f172a,2;i=-");
        }
        safetyEcu: CanNode {
            @display("p=140,88;i=automotive/realistic/ecu,#0f766e,35;t=Safety (0x080),t,#0f766e");
        }
        diagTester: CanNode {
            @display("p=287,88;i=automotive/realistic/client,#2563eb,35;t=ISO-TP Tester,t,#2563eb");
        }
        targetEcu: CanNode {
            @display("p=433,88;i=automotive/realistic/ecu,#d97706,35;t=ISO-TP Target,t,#b45309");
        }
        bulkEcu: CanNode {
            @display("p=580,88;i=automotive/realistic/ecu,#dc2626,35;t=CAN XL Bulk,t,#dc2626");
        }
        monitorEcu: CanNode {
            @display("p=360,235;i=automotive/realistic/monitor,#475569,25;t=Monitor / PCAP,r,#475569");
        }
    connections:
        safetyEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        diagTester.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        targetEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        bulkEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        monitorEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
}
