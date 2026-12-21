// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.ais;

import inet.physicallayer.wireless.common.radio.packetlevel.Radio;
import inet.physicallayer.wireless.common.contract.packetlevel.IRadio;

// Connects one transmitter and two listening radios to the AIS MAC. The MAC can tune the
// receivers as channel assignments change. Carrier-sense Class B uses the sensing
// configuration selected by AisVessel.
//
module AisRadioPort
{
    parameters:
        string radioMediumModule; // Path to the shared medium as resolved by the radio.
        string mobilityModule; // Path to the mobility model providing position and orientation.
        string receiverRadioType = default("AisTunableRadio"); // AisMac requires an AisTunableRadio implementation for regional retuning.
        bool carrierSense = default(false); // Enable carrier sensing for Class B CS operation.
        string receptionModel @enum("threshold","gmsk") = default("threshold"); // Use a threshold decision or the GMSK reception probability model.
        *.radioMediumModule = this.radioMediumModule;
        *.signalAnalogRepresentation = "scalar";
        *.antenna.mobilityModule = this.mobilityModule;
        *.receiver.energyDetection = -110dBm;
        @display("bgb=440,240;i=block/wrxtx");
    gates:
        input transmitIn; // Frames from the MAC for transmission.
        output receiveOut[2]; // Frames from each listening path to the MAC.
    submodules:
        transmitter: Radio {
            parameters:
                @statistic[rfTransmissions](source=transmissionStarted; record=count?); // Transmissions started by the AIS radio, including frames that no peer decodes.
                initialRadioMode = "transmitter";
                transmitter.typename = "AisTransmitter";
                transmitter.rampUpBits = parent.carrierSense ? 3 : 8;
                receiver.typename = "GenericReceiver";
                receiver.analogModel.defaultCenterFrequency = 161.975MHz;
                receiver.analogModel.defaultBandwidth = 25kHz;
                @display("p=110,120;i=block/wtx");
        }
        receiver[2]: <receiverRadioType> like IRadio {
            parameters:
                initialRadioMode = "receiver";
                allowConcurrentReceptions = true;
                receiver.typename = default("AisReceiver");
                transmitter.typename = "GenericTransmitter";
                transmitter.bitrate = 9600bps;
                receiver.centerFrequency = index == 0 ? 161.975MHz : 162.025MHz;
                receiver.receptionModel = default(parent.receptionModel);
                @display("p=260,120,row,110;i=block/wrx");
        }
    connections allowunconnected:
        transmitIn --> transmitter.upperLayerIn;
        for i=0..1 {
            receiver[i].upperLayerOut --> receiveOut[i];
        }
}
