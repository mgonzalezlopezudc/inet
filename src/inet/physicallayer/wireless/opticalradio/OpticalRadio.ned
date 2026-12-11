// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.opticalradio;

import inet.physicallayer.wireless.generic.GenericRadio;

module OpticalRadio extends GenericRadio
{
    parameters:
        double opticalChannel @unit(Hz) = default(1kHz); // Abstract channel label within the medium's wavelength profile
        double opticalBandwidth @unit(Hz) = default(1Hz);
        double opticalSensitivity @unit(W);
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
}
