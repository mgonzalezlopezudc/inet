// SPDX-License-Identifier: LGPL-3.0-or-later
package inet.showcases.maritimecapstone.access;

import inet.applications.ranging.AdaptiveAcousticAccess;
import inet.showcases.maritimecapstone.SmartOceanObservatory;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

network AdaptiveAccess extends SmartOceanObservatory
{
    submodules:
        primaryMedium: AcousticRadioMedium;
        controller: AdaptiveAcousticAccess {
            sourceModule = "^.source.app[0]";
            sinkModule = "^.gateway.app[0]";
        }
}
