// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.vdes;

// Extends the shared VDES medium with satellite path loss. Use it when satellite and
// surface stations participate in the same VHF network.
//
module VdesSatelliteRadioMedium extends VdesRadioMedium
{
    parameters:
        pathLoss.typename = default("VdeSatellitePathLoss");
        mediumLimitCache.maxTransmissionDuration = default(2400ms);
        @display("i=maritime/sat_medium");
}
