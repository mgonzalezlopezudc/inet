// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticmodemtiming;

import inet.queueing.filter.ContentBasedFilter;

// Transmits one 32-byte service unit in 3.9 s and refuses per-packet
// bitrate overrides.
module FixedModemTimingTx
{
    parameters:
        string mobilityModule; // Path to the mobility model providing position and orientation.
        double centerFrequency @unit(Hz); // Center of the operating frequency band.
        double power @unit(W); // Transmit power of the modem service unit.
        @display("bgb=320,280;i=block/wtx");
    gates:
        input in; // Headerless service unit for the fixed-duration modem.
    submodules:
        serviceLength: ContentBasedFilter {
            packetFilter = expr(dataLength == 256b && !has(SignalBitrateReq));
            @display("p=160,90;i=block/filter");
        }
        radio: FixedAcousticModemRadio {
            initialRadioMode = "transmitter";
            antenna.mobilityModule = parent.mobilityModule;
            transmitter.analogModel.centerFrequency = parent.centerFrequency;
            transmitter.analogModel.bandwidth = 4kHz;
            transmitter.analogModel.power = parent.power;
            receiver.analogModel.defaultCenterFrequency = parent.centerFrequency;
            receiver.analogModel.defaultBandwidth = 4kHz;
            @display("p=160,200;i=block/wtx");
        }
    connections allowunconnected:
        in --> serviceLength.in;
        serviceLength.out --> radio.upperLayerIn;
}
