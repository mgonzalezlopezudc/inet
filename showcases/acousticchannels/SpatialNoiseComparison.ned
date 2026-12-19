// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.acousticchannels;

import inet.queueing.sink.PassivePacketSink;

// Receive the same packet at two stations equally far from the transmitter.
network SpatialNoiseComparison extends AcousticChannelComparison
{
    submodules:
        secondSink: PassivePacketSink {
            @display("p=455,75");
        }
    connections allowunconnected:
        thirdRadio.upperLayerOut --> secondSink.in;
}
