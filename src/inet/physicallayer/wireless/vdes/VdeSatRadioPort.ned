// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.vdes;

import inet.physicallayer.wireless.common.contract.packetlevel.IRadio;

// Selects uplink or downlink listening frequencies according to the station role.
// Enabling sharing adds a second receiver for the shared band. Connect both receive
// paths to VdeSatMac when sharing is enabled.
//
module VdeSatRadioPort
{
    parameters:
        bool satellite; // Listen on the uplink at the satellite or the downlink at a mobile station.
        bool listen = default(true); // Start receive paths in receiver mode when true, otherwise in sleep mode.
        bool enableSharing = default(false); // Add a receiver tuned to the shared channel.
        string receiverRadioType = default("VdesRadio"); // NED radio type instantiated for each receive path.
        string mobilityModule; // Path to the mobility model providing position and orientation.
        string radioMediumModule; // Path to the shared medium as resolved by the radio.
        double sensitivity @unit(dBm) = default(-109dBm); // Minimum received signal power for decoding.
        *.radioMediumModule = this.radioMediumModule;
        *.antenna.mobilityModule = this.mobilityModule;
        *.receiver.energyDetection = this.sensitivity;
        *.receiver.analogModel.defaultSensitivity = this.sensitivity;
        @display("bgb=500,240;i=block/wrxtx");
    gates:
        input transmitIn; // Frames from the MAC for transmission.
        output receiveOut; // Frames from each listening path to the MAC.
        output sharedReceiveOut; // Frames received by the optional shared-band radio.
    submodules:
        transmitter: VdesRadio {
            initialRadioMode = "transmitter";
            receiver.analogModel.defaultCenterFrequency = parent.satellite ? 161.9125MHz : 157.3125MHz;
            receiver.analogModel.defaultBandwidth = 50kHz;
            @display("p=110,120;i=block/wtx");
        }
        receiver: <receiverRadioType> like IRadio {
            initialRadioMode = parent.listen ? "receiver" : "sleep";
            transmitter.typename = "VdesTransmitter";
            receiver.typename = "VdesReceiver";
            receiver.analogModel.defaultCenterFrequency = parent.satellite ? 157.3125MHz : 161.9125MHz;
            receiver.analogModel.defaultBandwidth = 50kHz;
            @display("p=250,120;i=block/wrx");
        }
        sharedReceiver: <receiverRadioType> like IRadio if enableSharing {
            initialRadioMode = parent.listen ? "receiver" : "sleep";
            transmitter.typename = "VdesTransmitter";
            receiver.typename = "VdesReceiver";
            receiver.analogModel.defaultCenterFrequency = parent.satellite ? 157.2625MHz : 161.8375MHz;
            receiver.analogModel.defaultBandwidth = parent.satellite ? 50kHz : 100kHz;
            @display("p=390,120;i=block/wrx");
        }
    connections allowunconnected:
        transmitIn --> transmitter.upperLayerIn;
        receiver.upperLayerOut --> receiveOut;
        sharedReceiver.upperLayerOut --> sharedReceiveOut if enableSharing;
}
