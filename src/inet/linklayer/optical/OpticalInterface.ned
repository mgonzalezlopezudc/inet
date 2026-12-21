// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.optical;

import inet.linklayer.common.WirelessInterface;

// Half-duplex interface for isolated line-of-sight optical packet experiments.
// The MAC uses neither acknowledgements nor carrier sensing.
module OpticalInterface extends WirelessInterface
{
    parameters:
        double bitrate @unit(bps) = default(1Mbps); // Data rate used to translate a packet length into airtime.
        double emittedPower @unit(W); // Optical power launched into the beam.
        double sensitivity @unit(W); // Minimum received signal power for decoding.
        string antennaMobilityType = default(""); // Optional independent antenna mobility, otherwise use the host pose.
        energySourceModule = default("");
        queue.typename = default("DropTailQueue");
        queue.packetCapacity = default(8);
        mac.typename = "AckingMac";
        mac.bitrate = this.bitrate;
        mac.mtu = default(1500B);
        mac.headerLength = 23B;
        mac.useAck = false;
        mac.fullDuplex = false;
        mac.promiscuous = false;
        radio.typename = "OpticalRadio";
        radio.antenna.mobility.typename = this.antennaMobilityType;
        radio.transmitter.bitrate = this.bitrate;
        radio.transmitter.analogModel.power = this.emittedPower;
        radio.opticalSensitivity = this.sensitivity;
        @display("i=maritime/optical_nic");
}
