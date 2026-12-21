// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.opticalradio;

import inet.physicallayer.wireless.generic.GenericRadio;

// Models a whole-packet optical link on OpticalRadioMedium. Use matching abstract
// channel labels at both ends. Orient the transmitter beam and receiver aperture with
// the mobility models.
//
module OpticalRadio extends GenericRadio
{
    parameters:
        double opticalChannel @unit(Hz) = default(1kHz); // Abstract channel label within the medium's wavelength profile
        double opticalBandwidth @unit(Hz) = default(1Hz); // Width of the abstract optical band used to match peers.
        double opticalSensitivity @unit(W); // Minimum received optical power required for decoding.
        signalAnalogRepresentation = "scalar";
        receiver.typename = "OpticalReceiver";
        antenna.typename = "IsotropicAntenna";
        separateTransmissionParts = false;
        separateReceptionParts = false;
        allowConcurrentReceptions = true; // Observe candidate arrivals through completion
        allowConcurrentTransmissions = false;
        transmitter.analogModel.centerFrequency = this.opticalChannel;
        transmitter.analogModel.bandwidth = this.opticalBandwidth;
        receiver.analogModel.defaultCenterFrequency = this.opticalChannel;
        receiver.analogModel.defaultBandwidth = this.opticalBandwidth;
        receiver.sensitivity = this.opticalSensitivity;
        @class(OpticalRadio);
        @display("i=maritime/optical_radio");
}
