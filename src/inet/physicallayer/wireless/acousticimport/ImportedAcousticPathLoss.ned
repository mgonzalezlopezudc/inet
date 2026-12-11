// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticimport;

import inet.common.Module;
import inet.physicallayer.wireless.common.contract.packetlevel.IPathLoss;

module ImportedAcousticPathLoss extends Module like IPathLoss
{
    parameters:
        string channelDataModule;
        @class(ImportedAcousticPathLoss);
        @display("i=block/control");
}
