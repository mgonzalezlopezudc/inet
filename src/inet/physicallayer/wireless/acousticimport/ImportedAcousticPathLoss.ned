// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticimport;

import inet.common.Module;
import inet.physicallayer.wireless.common.contract.packetlevel.IPathLoss;

// Uses the effective power gain of the imported path selected at transmission departure.
// Pair it with ImportedAcousticPropagation and the same AcousticChannelData to keep
// attenuation and delay consistent.
//
module ImportedAcousticPathLoss extends Module like IPathLoss
{
    parameters:
        string channelDataModule; // Path to the shared AcousticChannelData instance for this medium.
        @class(ImportedAcousticPathLoss);
        @display("i=maritime/path_loss");
}
