// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticmodemtiming;

import inet.physicallayer.wireless.common.radio.packetlevel.Radio;

// Passes service packets through the packet-level radio without a PHY header.
module FixedAcousticModemRadio extends Radio
{
    parameters:
        signalAnalogRepresentation = "dimensional";
        separateTransmissionParts = false;
        separateReceptionParts = false;
        transmitter.typename = "FixedAcousticModemTransmitter";
        receiver.typename = "FixedAcousticModemReceiver";
        @display("i=maritime/acoustic_radio");
}
