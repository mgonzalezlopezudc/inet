//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.can.rtroneshot;

import inet.node.can.CanNode;
import inet.physicallayer.wired.can.CanBus;

network CanRtrOneShotShowcase
{
    @display("bgb=680,320,#f8fafc");
    @figure[footerBg](type=rectangle; pos=0,276; size=680,44; fillColor=#1e293b; lineColor=#1e293b);
    @figure[footerTitle](type=text; pos=18,284; text="CAN Remote Frames (RTR) & One-Shot Mode Showcase"; font=Sans,11,bold; color=#f8fafc);
    @figure[footerSub](type=text; pos=18,301; text="On-Demand RTR Polling vs. Periodic Streaming · Normal Retry vs. One-Shot"; font=Sans,8; color=#94a3b8);
    @figure[termLeft](type=rectangle; pos=66,162; size=32,16; fillColor=#e2e8f0; lineColor=#475569; cornerRadius=3);
    @figure[termLeftText](type=text; pos=82,170; anchor=c; text="120 Ω"; font=Sans,7,bold; color=#334155);
    @figure[termRight](type=rectangle; pos=582,162; size=32,16; fillColor=#e2e8f0; lineColor=#475569; cornerRadius=3);
    @figure[termRightText](type=text; pos=598,170; anchor=c; text="120 Ω"; font=Sans,7,bold; color=#334155);
    submodules:
        bus: CanBus {
            @display("p=340,170;b=480,10,rect,#334155,#0f172a,2;i=-");
        }
        masterEcu: CanNode {
            @display("p=160,88;i=automotive/realistic/ecu,#2563eb,35;t=Master (RTR / Retry),t,#2563eb");
        }
        sensorEcu: CanNode {
            @display("p=340,88;i=automotive/realistic/ecu,#0f766e,35;t=Sensor (Auto-Reply),t,#0f766e");
        }
        highPrioEcu: CanNode {
            @display("p=520,88;i=automotive/realistic/ecu,#dc2626,35;t=High-Prio Contender,t,#dc2626");
        }
        monitorEcu: CanNode {
            @display("p=340,235;i=automotive/realistic/monitor,#475569,25;t=Monitor / PCAP,r,#475569");
        }
    connections:
        masterEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        sensorEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        highPrioEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        monitorEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
}
