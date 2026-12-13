// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.janusper;

import inet.physicallayer.wireless.janus.JanusTransmitter;

// Combines JANUS chip timing with the profile identity required by JanusPerReceiver. Use
// matching metadata for the frame size, frequency band and phase durations.
//
module JanusPerTransmitter extends JanusTransmitter
{
    parameters:
        string profileId; // Simulation profile identity carried by the transmission.
        string metadataFile; // Phased acoustic PER profile for the baseline frame.
        @class(JanusPerTransmitter);
}
