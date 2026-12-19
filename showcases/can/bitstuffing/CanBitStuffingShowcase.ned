//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.can.bitstuffing;

import inet.node.can.CanNode;
import inet.physicallayer.wired.can.CanBus;

network CanBitStuffingShowcase
{
    @display("bgb=600,290,#f8fafc");
    @figure[footerBg](type=rectangle; pos=0,246; size=600,44; fillColor=#1e293b; lineColor=#1e293b);
    @figure[footerTitle](type=text; pos=18,254; text="CAN Bit-Stuffing Overhead & Payload Sensitivity"; font=Sans,11,bold; color=#f8fafc);
    @figure[footerSub](type=text; pos=18,271; text="Dynamic vs. Fixed Stuffing · 0xAA vs. 0x00 vs. Worst-Case · CC / FD / XL"; font=Sans,8; color=#94a3b8);
    @figure[termLeft](type=rectangle; pos=86,187; size=32,16; fillColor=#e2e8f0; lineColor=#475569; cornerRadius=3);
    @figure[termLeftText](type=text; pos=102,195; anchor=c; text="120 Ω"; font=Sans,7,bold; color=#334155);
    @figure[termRight](type=rectangle; pos=482,187; size=32,16; fillColor=#e2e8f0; lineColor=#475569; cornerRadius=3);
    @figure[termRightText](type=text; pos=498,195; anchor=c; text="120 Ω"; font=Sans,7,bold; color=#334155);
    submodules:
        bus: CanBus {
            @display("p=300,195;b=360,10,rect,#334155,#0f172a,2;i=-");
        }
        txEcu: CanNode {
            @display("p=185,100;i=automotive/realistic/ecu,#2563eb,35;t=Transmitter (0xAA / 0x00),t,#2563eb");
        }
        rxEcu: CanNode {
            @display("p=415,100;i=automotive/realistic/monitor,#0f766e,30;t=Receiver / PCAP,t,#0f766e");
        }
    connections:
        txEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        rxEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
}
