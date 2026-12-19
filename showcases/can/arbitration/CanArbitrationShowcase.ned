//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.can.arbitration;

import inet.node.can.CanNode;
import inet.physicallayer.wired.can.CanBus;
import inet.visualizer.contract.IAutomotiveBusVisualizer;

network CanArbitrationShowcase
{
    @display("bgb=720,320,#f8fafc");
    @figure[footerBg](type=rectangle; pos=0,276; size=720,44; fillColor=#1e293b; lineColor=#1e293b);
    @figure[footerTitle](type=text; pos=18,284; text="CAN CSMA/CR Arbitration & Frame Format Showcase"; font=Sans,11,bold; color=#f8fafc);
    @figure[footerSub](type=text; pos=18,301; text="ISO 11898-1:2024 · Classical CAN · CAN FD (BRS) · CAN XL · 500 kbps Nominal Bus"; font=Sans,8; color=#94a3b8);
    @figure[termLeft](type=rectangle; pos=66,162; size=32,16; fillColor=#e2e8f0; lineColor=#475569; cornerRadius=3);
    @figure[termLeftText](type=text; pos=82,170; anchor=c; text="120 Ω"; font=Sans,7,bold; color=#334155);
    @figure[termRight](type=rectangle; pos=622,162; size=32,16; fillColor=#e2e8f0; lineColor=#475569; cornerRadius=3);
    @figure[termRightText](type=text; pos=638,170; anchor=c; text="120 Ω"; font=Sans,7,bold; color=#334155);
    submodules:
        busVisualizer: <default("")> like IAutomotiveBusVisualizer if typename != "";
        bus: CanBus {
            @display("p=360,170;b=520,10,rect,#334155,#0f172a,2;i=-");
        }
        brakeEcu: CanNode {
            @display("p=140,88;i=automotive/realistic/ecu,#0f766e,35;t=ID 0x080 (Highest),t,#0f766e");
        }
        powertrainEcu: CanNode {
            @display("p=287,88;i=automotive/realistic/ecu,#2563eb,35;t=ID 0x100,t,#2563eb");
        }
        bodyEcu: CanNode {
            @display("p=433,88;i=automotive/realistic/ecu,#d97706,35;t=ID 0x200,t,#b45309");
        }
        telemetryEcu: CanNode {
            @display("p=580,88;i=automotive/realistic/ecu,#dc2626,35;t=ID 0x300 (Lowest),t,#dc2626");
        }
        monitorEcu: CanNode {
            @display("p=360,235;i=automotive/realistic/monitor,#475569,25;t=Bus Monitor,r,#475569");
        }
    connections:
        brakeEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        powertrainEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        bodyEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        telemetryEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        monitorEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
}
