// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.ais;

import inet.physicallayer.wireless.common.base.packetlevel.SnirReceiverBase;
import inet.physicallayer.wireless.common.contract.packetlevel.IReceiver;

// Receives on the tuned AIS channel using either a threshold decision or the GMSK
// probability model. Energy detection is used for sensing and can differ from the
// sensitivity for decoding.
//
module AisReceiver extends SnirReceiverBase like IReceiver
{
    parameters:
        double centerFrequency @unit(Hz); // Center of the operating frequency band.
        double sensitivity @unit(dBm) = default(-107dBm); // Minimum received signal power for decoding.
        double energyDetection @unit(dBm) = default(-110dBm); // Received power threshold for declaring the listening band busy.
        string receptionModel @enum("threshold","gmsk") = default("threshold"); // Use a threshold decision or the GMSK reception probability model.
        snirThreshold = default(6dB);
        snirThresholdMode = "min";
        @class(AisReceiver);
}
