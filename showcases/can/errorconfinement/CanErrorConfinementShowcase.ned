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
    @display("bgb=660,290,#f8fafc");
    @figure[footerBg](type=rectangle; pos=0,246; size=660,44; fillColor=#1e293b; lineColor=#1e293b);
    @figure[footerTitle](type=text; pos=18,254; text="CAN Error Confinement & Bus-Off Recovery Showcase"; font=Sans,11,bold; color=#f8fafc);
    @figure[footerSub](type=text; pos=18,271; text="ISO 11898-1:2024 Clause 8.1.4 · TEC/REC · Error Passive · 128×11-Bit Recovery"; font=Sans,8; color=#94a3b8);
    @figure[termLeft](type=rectangle; pos=66,187; size=32,16; fillColor=#e2e8f0; lineColor=#475569; cornerRadius=3);
    @figure[termLeftText](type=text; pos=82,195; anchor=c; text="120 Ω"; font=Sans,7,bold; color=#334155);
    @figure[termRight](type=rectangle; pos=562,187; size=32,16; fillColor=#e2e8f0; lineColor=#475569; cornerRadius=3);
    @figure[termRightText](type=text; pos=578,195; anchor=c; text="120 Ω"; font=Sans,7,bold; color=#334155);
    submodules:
        bus: CanBus {
            @display("p=330,195;b=460,10,rect,#334155,#0f172a,2;i=-");
        }
        faultyEcu: CanNode {
            @display("p=150,100;i=automotive/realistic/ecu,#dc2626,40;t=Faulty TX (0x100),t,#dc2626");
        }
        healthyEcu: CanNode {
            @display("p=330,100;i=automotive/realistic/ecu,#0f766e,35;t=Healthy TX (0x200),t,#0f766e");
        }
        observerEcu: CanNode {
            @display("p=510,100;i=automotive/realistic/monitor,#475569,25;t=Observer (REC),t,#475569");
        }
    connections:
        faultyEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        healthyEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        observerEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
}
