// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticimport;

import inet.physicallayer.wireless.common.base.packetlevel.PropagationBase;

module ImportedAcousticPropagation extends PropagationBase
{
    parameters:
        string channelDataModule;
        propagationSpeed = default(1500mps);
        @class(ImportedAcousticPropagation);
}
