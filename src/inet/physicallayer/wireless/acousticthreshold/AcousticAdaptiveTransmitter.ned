// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.physicallayer.wireless.acousticthreshold;

import inet.physicallayer.wireless.generic.GenericTransmitter;

// Two fixed settings and an ideal or packet-based feedback policy for a dedicated link.
// The inherited bitrate and analogModel.power define the robust setting.
module AcousticAdaptiveTransmitter extends GenericTransmitter
{
    parameters:
        string policy @enum("robust","fast","adaptive") = default("adaptive");
        string feedbackRadio; // Radio containing the matching AcousticRateReceiver.
        string feedbackReturnReceiver = default(""); // Local reverse-link radio, empty selects ideal notifications.
        string feedbackReturnTransmitter = default(""); // Expected remote reverse-link transmitter.
        double fastBitrate @unit(bps); // Greater than bitrate.
        double fastPower @unit(W); // Positive and no greater than analogModel.power.
        double margin @unit(dB) = default(0dB); // Extra projected SNIR required to use fast mode.
        double feedbackLifetime @unit(s); // Exclusive age limit measured from reception completion.
        int parityDataBlocks = default(0); // Zero disables coding. Otherwise split the payload into this many padded blocks and append one parity block.
        @class(AcousticAdaptiveTransmitter);
        @signal[fastMode](type=bool);
        @statistic[fastMode](source=fastMode; record=vector);
        @signal[decoded](type=bool);
        @statistic[decoded](source=decoded; record=vector);
        @signal[feedbackAccepted](type=bool);
        @statistic[feedbackAccepted](source=feedbackAccepted; record=vector);
        @display("i=maritime/acoustic_tx");
}
