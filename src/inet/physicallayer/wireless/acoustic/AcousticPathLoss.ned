// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acoustic;

import inet.common.Module;
import inet.physicallayer.wireless.common.contract.packetlevel.IPathLoss;

// Models spreading and Thorp absorption relative to a reference distance.
// The frequency should be above a few hundred Hz, the domain of the empirical
// absorption approximation. AcousticSspPropagation can select a single
// reflected path. The direct range remains an upper bound for filtering.
module AcousticPathLoss extends Module like IPathLoss
{
    parameters:
        double referenceDistance @unit(m) = default(1m); // Reference range for the spreading and absorption calculation.
        double spreadingFactor = default(1.5); // Exponent governing geometric spreading with range.
        bool enableDopplerPenalty = default(false); // Apply opt-in radial-velocity Doppler SNR penalty for mobile nodes.
        double dopplerCoherenceBandwidth @unit(Hz) = default(20Hz); // Carrier-offset tolerance bandwidth (3 dB penalty when |df| == B_coh).
        @class(AcousticPathLoss);
        @display("i=maritime/path_loss");
}
