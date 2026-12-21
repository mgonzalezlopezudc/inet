// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acousticfama;

import inet.physicallayer.wireless.generic.GenericRadio;

// Whole-frame acoustic radio that can report an independently valid FAMA DATA identity.
module AcousticFamaIdentityRadio extends GenericRadio
{
    parameters:
        separateReceptionParts = default(false);
        @class(physicallayer::AcousticFamaIdentityRadio);
        @display("i=maritime/acoustic_radio");
}
