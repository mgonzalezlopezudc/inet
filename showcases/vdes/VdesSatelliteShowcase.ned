// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.vdes;

import inet.examples.vdes.VdesSatelliteHarbor;

// Uses the satellite harbor to study satellite delivery and shared access with
// terrestrial VDE.
//
network VdesSatelliteShowcase extends VdesSatelliteHarbor
{
    @display("bgb=640,340,#edf5fb");
    @figure[sea](type=rectangle; pos=0,187; size=640,153; fillColor=#cceaf3; lineColor=#7ab4c4; zIndex=-1);
    @figure[horizon](type=polyline; points=0,187,640,187; lineColor=#4fa3aa; lineWidth=2);
}
