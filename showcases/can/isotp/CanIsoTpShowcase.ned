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
    @display("bgb=660,290,#f8fafc");
    @figure[footerBg](type=rectangle; pos=0,246; size=660,44; fillColor=#1e293b; lineColor=#1e293b);
    @figure[footerTitle](type=text; pos=18,254; text="ISO-TP (ISO 15765-2) Segmented Diagnostics Showcase"; font=Sans,11,bold; color=#f8fafc);
    @figure[footerSub](type=text; pos=18,271; text="Classical CAN (8 B) vs. CAN FD + BRS (64 B @ 2 Mbps) · SocketCAN DLT 227"; font=Sans,8; color=#94a3b8);
    @figure[termLeft](type=rectangle; pos=66,187; size=32,16; fillColor=#e2e8f0; lineColor=#475569; cornerRadius=3);
    @figure[termLeftText](type=text; pos=82,195; anchor=c; text="120 Ω"; font=Sans,7,bold; color=#334155);
    @figure[termRight](type=rectangle; pos=562,187; size=32,16; fillColor=#e2e8f0; lineColor=#475569; cornerRadius=3);
    @figure[termRightText](type=text; pos=578,195; anchor=c; text="120 Ω"; font=Sans,7,bold; color=#334155);
    submodules:
        bus: CanBus {
            @display("p=330,195;b=460,10,rect,#334155,#0f172a,2;i=-");
        }
        diagTester: CanNode {
            @display("p=150,100;i=automotive/realistic/client,#2563eb,35;t=OBD-II Tester (0x7E0),t,#2563eb");
        }
        engineEcu: CanNode {
            @display("p=330,100;i=automotive/realistic/ecu,#0f766e,35;t=Engine ECU (0x7E8),t,#0f766e");
        }
        busSniffer: CanNode {
            @display("p=510,100;i=automotive/realistic/monitor,#475569,25;t=PCAP Sniffer,t,#475569");
        }
    connections:
        diagTester.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        engineEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        busSniffer.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
}
