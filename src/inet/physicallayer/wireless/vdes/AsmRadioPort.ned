// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.vdes;

import inet.physicallayer.wireless.common.contract.packetlevel.IRadio;

// Connects the ASM MAC to a transmitter and two receivers, one for each ASM channel.
// Both receivers share the station's mobility and signal detection settings.
//
module AsmRadioPort
{
    parameters:
        string mobilityModule; // Path to the mobility model providing position and orientation.
        string radioMediumModule; // Path to the shared medium as resolved by the radio.
        string receiverRadioType = default("VdesRadio"); // NED radio type instantiated for each receive path.
        double sensitivity @unit(dBm) = default(-109dBm); // Minimum received signal power for decoding.
        *.radioMediumModule = this.radioMediumModule;
        *.antenna.mobilityModule = this.mobilityModule;
        *.receiver.energyDetection = this.sensitivity;
        *.receiver.analogModel.defaultSensitivity = this.sensitivity;
        *.receiver.analogModel.defaultBandwidth = 16kHz;
        @display("bgb=440,240;i=block/wrxtx");
    gates:
        input transmitIn; // Frames from the MAC for transmission.
        output receiveOut[2]; // Frames from each listening path to the MAC.
    submodules:
        transmitter: VdesRadio {
            initialRadioMode = "transmitter";
            receiver.analogModel.defaultCenterFrequency = 161.950MHz;
            @display("p=110,120;i=block/wtx");
        }
        receiver[2]: <receiverRadioType> like IRadio {
            initialRadioMode = "receiver";
            transmitter.typename = "VdesTransmitter";
            receiver.typename = "VdesReceiver";
            receiver.analogModel.defaultCenterFrequency = index == 0 ? 161.950MHz : 162.000MHz;
            @display("p=260,120,row,110;i=block/wrx");
        }
    connections allowunconnected:
        transmitIn --> transmitter.upperLayerIn;
        for i=0..1 {
            receiver[i].upperLayerOut --> receiveOut[i];
        }
}
