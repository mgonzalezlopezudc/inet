// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.vdes;

import inet.examples.vdes.VdesHarbor;

// Uses the VDES harbor to compare coastal channel access, application-specific messages
// and terrestrial data transfers.
//
network VdesCoastalShowcase extends VdesHarbor
{
    @display("bgb=705,348,#e6f4fa");
    @figure[land](type=rectangle; pos=0,0; size=705,127; fillColor=#e3efe2; lineColor=#a6cbbd; zIndex=-1);
    @figure[waterline](type=polyline; points=0,128,705,128; lineColor=#4fa3aa; lineWidth=2);
}
