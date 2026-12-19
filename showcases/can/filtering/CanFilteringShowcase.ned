//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.can.filtering;

import inet.node.can.CanNode;
import inet.physicallayer.wired.can.CanBus;

network CanFilteringShowcase
{
    @display("bgb=720,320,#f8fafc");
    @figure[footerBg](type=rectangle; pos=0,276; size=720,44; fillColor=#1e293b; lineColor=#1e293b);
    @figure[footerTitle](type=text; pos=18,284; text="CAN XL Hardware Acceptance Filtering & VCID Isolation"; font=Sans,11,bold; color=#f8fafc);
    @figure[footerSub](type=text; pos=18,301; text="ISO 11898-1:2024 · ID / Mask · Virtual Channel ID (VCID) · Acceptance Field (AF)"; font=Sans,8; color=#94a3b8);
    @figure[termLeft](type=rectangle; pos=66,152; size=32,16; fillColor=#e2e8f0; lineColor=#475569; cornerRadius=3);
    @figure[termLeftText](type=text; pos=82,160; anchor=c; text="120 Ω"; font=Sans,7,bold; color=#334155);
    @figure[termRight](type=rectangle; pos=622,152; size=32,16; fillColor=#e2e8f0; lineColor=#475569; cornerRadius=3);
    @figure[termRightText](type=text; pos=638,160; anchor=c; text="120 Ω"; font=Sans,7,bold; color=#334155);
    submodules:
        bus: CanBus {
            @display("p=360,160;b=520,10,rect,#334155,#0f172a,2;i=-");
        }
        gatewayEcu: CanNode {
            @display("p=360,82;i=automotive/realistic/gateway,#1e40af,35;t=Central Gateway (4 Streams),t,#1e40af");
        }
        adasEcu: CanNode {
            @display("p=130,232;i=automotive/realistic/ecu,#7c3aed,35;t=VCID 1,r,#7c3aed");
        }
        powertrainEcu: CanNode {
            @display("p=280,232;i=automotive/realistic/ecu,#0f766e,35;t=VCID 2,r,#0f766e");
        }
        infotainmentEcu: CanNode {
            @display("p=435,232;i=automotive/realistic/ecu,#d97706,35;t=VCID 3,r,#b45309");
        }
        legacyEcu: CanNode {
            @display("p=585,232;i=automotive/realistic/ecu,#475569,35;t=0x200,r,#475569");
        }
    connections:
        gatewayEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        adasEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        powertrainEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        infotainmentEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
        legacyEcu.cang[0] <--> { @display("ls=#475569,2"); } <--> bus.port++;
}
