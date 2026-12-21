// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.acousticfama;

import inet.linklayer.common.WirelessInterface;

// Unicast research interface. Configure static address resolution.
module AcousticFamaInterface extends WirelessInterface
{
    parameters:
        double bitrate @unit(bps) = default(3200bps); // Data rate used to translate a packet length into airtime.
        double centerFrequency @unit(Hz) = default(11520Hz); // Center of the operating frequency band.
        double bandwidth @unit(Hz) = default(4160Hz); // Width of the operating frequency band.
        bool protectedIdentity = default(false); // Use the DATA format with a separately verifiable identity prefix.
        energySourceModule = default("");
        queue.typename = default("DropTailQueue");
        queue.packetCapacity = default(8);
        mac.typename = "AcousticFamaMac";
        mac.bitrate = this.bitrate;
        mac.protectedIdentity = this.protectedIdentity;
        radio.typename = this.protectedIdentity ? "AcousticFamaIdentityRadio" : "GenericRadio";
        radio.signalAnalogRepresentation = "dimensional";
        radio.switchingTimes = "ms 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0";
        radio.transmitter.bitrate = this.bitrate;
        radio.transmitter.headerLength = default(96b);
        radio.transmitter.preambleDuration = default(0.155s);
        radio.transmitter.analogModel.centerFrequency = this.centerFrequency;
        radio.transmitter.analogModel.bandwidth = this.bandwidth;
        radio.transmitter.analogModel.power = default(1uW);
        radio.receiver.typename = "AcousticReceiver";
        radio.receiver.analogModel.defaultCenterFrequency = this.centerFrequency;
        radio.receiver.analogModel.defaultBandwidth = this.bandwidth;
        radio.receiver.analogModel.defaultSensitivity = default(-140dBm);
        @display("i=maritime/acoustic_nic");
}
