// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.node.vdes;

// Specializes VdesVessel for a stationary shore station. The shore profile selects shore
// behavior for AIS and ASM and for terrestrial VDE when enabled. Configure the bulletin
// on terMac.
//
module VdesShoreStation extends VdesVessel
{
    parameters:
        aisProfile = "shore";
        mobility.typename = "StationaryMobility";
        @display("i=maritime/coaststation");
}
