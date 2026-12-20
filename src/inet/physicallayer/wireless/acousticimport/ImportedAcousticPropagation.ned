// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticimport;

import inet.physicallayer.wireless.common.base.packetlevel.PropagationBase;

// Looks up the directed transmitter-to-receiver path at departure and attaches the
// selected snapshot to the arrival. The dataset must cover the departure time and
// contain bindings for both endpoints.
//
module ImportedAcousticPropagation extends PropagationBase
{
    parameters:
        string channelDataModule; // Path to the shared AcousticChannelData instance for this medium.
        propagationSpeed = default(1500mps);
        @class(ImportedAcousticPropagation);
        @display("i=maritime/ssp_propagation");
}
