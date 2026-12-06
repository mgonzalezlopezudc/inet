//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.physicallayer.wired.flexray;

// The PHY supplies the encoded duration. This channel supplies propagation.
channel FlexRayWire extends ned.DatarateChannel
{
    datarate = 10Mbps;
}
