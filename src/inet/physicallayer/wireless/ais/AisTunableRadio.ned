// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.ais;

import inet.physicallayer.wireless.common.radio.packetlevel.Radio;

// Allows the AIS MAC to retune the listening channel at runtime. Use inside AisRadioPort
// to keep radio tuning synchronized with access decisions.
//
module AisTunableRadio extends Radio
{
    parameters:
        receiver.typename = default("AisReceiver");
        @class(AisTunableRadio);
}
