// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.vdes;

// Connects a terrestrial VDE transmitter and four listening paths to the MAC. The
// receivers share the station coordinator so local transmissions can affect reception.
//
module VdeTerRadioPort
{
    parameters:
        string mobilityModule; // Path to the mobility model providing position and orientation.
        string radioMediumModule; // Path to the shared medium as resolved by the radio.
        string transmissionCoordinatorModule; // Path to the station coordinator that arbitrates shared radio equipment.
        double sensitivity @unit(dBm) = default(-109dBm); // Minimum received signal power for decoding.
        *.radioMediumModule = this.radioMediumModule;
        *.antenna.mobilityModule = this.mobilityModule;
        *.receiver.energyDetection = this.sensitivity;
        *.receiver.analogModel.defaultSensitivity = this.sensitivity;
        @display("bgb=660,240;i=block/wrxtx");
    gates:
        input transmitIn; // Frames from the MAC for transmission.
        output receiveOut[4]; // Lower and upper bulletin paths at 0 and 1, lower and upper data paths at 2 and 3.
    submodules:
        transmitter: VdesRadio {
            initialRadioMode = "transmitter";
            receiver.analogModel.defaultCenterFrequency = 157.200MHz;
            receiver.analogModel.defaultBandwidth = 25kHz;
            @display("p=100,120;i=block/wtx");
        }
        receiver[4]: VdesCoSiteRadio {
            initialRadioMode = index == 3 ? "sleep" : "receiver";
            transmissionCoordinatorModule = parent.transmissionCoordinatorModule;
            vdesService = 2;
            transmitter.typename = "VdesTransmitter";
            receiver.typename = "VdesReceiver";
            receiver.analogModel.defaultCenterFrequency = index == 0 ? 157.200MHz : index == 1 ? 161.800MHz :
                index == 2 ? 157.2375MHz : 161.8375MHz;
            receiver.analogModel.defaultBandwidth = index >= 2 ? 100kHz : 25kHz;
            @display("p=230,120,row,110;i=block/wrx");
        }
    connections allowunconnected:
        transmitIn --> transmitter.upperLayerIn;
        for i=0..3 {
            receiver[i].upperLayerOut --> receiveOut[i];
        }
}
