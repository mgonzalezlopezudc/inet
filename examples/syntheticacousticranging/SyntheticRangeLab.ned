// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.syntheticacousticranging;

import inet.applications.ranging.SyntheticRangeReplay;

// Replays groups of range observations at their recorded times in a single coordinate
// frame.
//
network SyntheticRangeLab
{
    submodules:
        replay: SyntheticRangeReplay {
            frameId = "static-lab";
            referenceIds = ["origin", "east", "south", "up"];
            @display("p=125,75");
        }
}
