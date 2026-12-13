// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticmodemtiming;

import inet.physicallayer.wireless.generic.GenericRadio;
import inet.queueing.filter.ContentBasedFilter;

// Transmits one 32-byte service unit in 3.9 s. The input expects
// protocol-tagged packets and refuses per-packet bitrate overrides.
module FixedModemTimingTx
{
    parameters:
        string mobilityModule;
        double centerFrequency @unit(Hz);
        double power @unit(W);
    gates:
        input in;
    submodules:
        serviceLength: ContentBasedFilter {
            packetFilter = expr(dataLength == 256b && !has(SignalBitrateReq));
        }
        radio: GenericRadio {
            initialRadioMode = "transmitter";
            antenna.mobilityModule = parent.mobilityModule;
            signalAnalogRepresentation = "dimensional";
            // This simulator header accounts for part of the aggregate duration.
            transmitter.headerLength = 56b;
            transmitter.preambleDuration = 0s;
            transmitter.bitrate = 80bps;
            transmitter.analogModel.centerFrequency = parent.centerFrequency;
            transmitter.analogModel.bandwidth = 4kHz;
            transmitter.analogModel.power = parent.power;
            receiver.analogModel.defaultCenterFrequency = parent.centerFrequency;
            receiver.analogModel.defaultBandwidth = 4kHz;
        }
    connections allowunconnected:
        in --> serviceLength.in;
        serviceLength.out --> radio.upperLayerIn;
}
