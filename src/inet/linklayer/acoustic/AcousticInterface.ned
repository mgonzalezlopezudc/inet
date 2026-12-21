// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acoustic;

import inet.linklayer.common.WirelessInterface;

// Half-duplex acoustic IPv4 interface. The default MAC uses unslotted
// transmission without carrier sensing or acknowledgements. Use the same
// framing profile for all peers on a decodable acoustic channel.
// The default band and power are reference simulation parameters.
module AcousticInterface extends WirelessInterface
{
    parameters:
        double bitrate @unit(bps) = default(1000bps); // Data rate used to translate a packet length into airtime.
        double centerFrequency @unit(Hz) = default(11520Hz); // Center of the operating frequency band.
        double bandwidth @unit(Hz) = default(4160Hz); // Width of the operating frequency band.
        energySourceModule = default("");
        queue.typename = default("DropTailQueue");
        queue.packetCapacity = default(8);
        mac.typename = default("AckingMac");
        mac.bitrate = this.bitrate;
        mac.mtu = default(256B);
        mac.headerLength = default(23B);
        mac.useAck = default(false);
        mac.fullDuplex = default(false);
        mac.promiscuous = default(false);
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
