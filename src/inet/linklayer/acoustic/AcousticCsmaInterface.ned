// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acoustic;

import inet.linklayer.common.WirelessInterface;

// Acoustic interface using locally sensed CSMA with a bounded queue.
// The no-ACK profile uses an abstract frame and requires homogeneous peers.
// IPv4 and UDP checksums must be computed when serializing complete frames.
module AcousticCsmaInterface extends WirelessInterface
{
    parameters:
        double bitrate @unit(bps) = default(1000bps); // Data rate used to translate a packet length into airtime.
        double centerFrequency @unit(Hz) = default(11520Hz); // Center of the operating frequency band.
        double bandwidth @unit(Hz) = default(4160Hz); // Width of the operating frequency band.
        energySourceModule = default("");
        queue.typename = default("DropTailQueue");
        queue.packetCapacity = default(8);
        mac.typename = default("CsmaCaMac");
        mac.bitrate = this.bitrate;
        mac.mtu = default(256);
        mac.headerLength = default(17B);
        mac.useAck = default(false);
        mac.fcsMode = default("computed");
        mac.slotTime = default(0.1s);
        mac.cwMin = default(3);
        mac.cwMax = default(3);
        mac.cwMulticast = default(3);
        radio.typename = default("GenericRadio");
        radio.signalAnalogRepresentation = default("dimensional");
        radio.transmitter.bitrate = this.bitrate;
        radio.transmitter.headerLength = default(96b);
        radio.transmitter.preambleDuration = default(0.1s);
        radio.transmitter.analogModel.centerFrequency = this.centerFrequency;
        radio.transmitter.analogModel.bandwidth = this.bandwidth;
        radio.transmitter.analogModel.power = default(1uW);
        radio.receiver.typename = default("AcousticReceiver");
        radio.receiver.analogModel.defaultCenterFrequency = this.centerFrequency;
        radio.receiver.analogModel.defaultBandwidth = this.bandwidth;
        radio.receiver.analogModel.defaultSensitivity = default(-120dBm);
        @display("i=maritime/acoustic_nic");
}
