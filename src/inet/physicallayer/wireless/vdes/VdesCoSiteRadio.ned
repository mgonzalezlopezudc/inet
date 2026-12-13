// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.vdes;

import inet.physicallayer.wireless.ais.AisTunableRadio;

// Checks the station's transmission history for overlap with a received frame. The
// coordinator uses the service identity and isolation policy to determine whether
// reception is impaired.
//
module VdesCoSiteRadio extends AisTunableRadio
{
    parameters:
        string transmissionCoordinatorModule; // Path to the station coordinator that arbitrates shared radio equipment.
        int vdesService; // Local service code. AIS uses 0, ASM 1, terrestrial VDE 2 and satellite VDE 3.
        @class(VdesCoSiteRadio);
        @signal[coSiteDrop](type=long); // Reception lost to an overlapping local transmission under the isolation policy.
}
