// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.janusper;

import inet.physicallayer.wireless.acousticper.AcousticPerReceiver;

// Applies whole-packet error probabilities to the 64-bit JANUS baseline format. The
// profile supplies distinct preamble and data durations.
//
module JanusPerReceiver extends AcousticPerReceiver
{
    parameters:
        energyDetection = default(-87dBm);
        payloadLength = 64b;
        profileBitrate = 0bps; // The phased profile supplies explicit timing.
        @class(JanusPerReceiver);
        @display("i=maritime/acoustic_rx");
}
