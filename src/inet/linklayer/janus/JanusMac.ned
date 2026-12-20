// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.janus;

import inet.common.SimpleModule;

// Half-duplex JANUS access with fixed or adaptive in-band background estimation.
simple JanusMac extends SimpleModule
{
    parameters:
        string radioModule = default("^.radio"); // Path to the radio used for channel observations.
        double backgroundPower @unit(W) = default(1pW); // Fixed in-band background estimate for carrier sensing. Match it to the scenario's acoustic noise.
        string backgroundEstimationMode @enum("fixed","adaptive") = default("fixed"); // Use configured background power or adapt it from successive channel observations.
        bool singleRepeatService = default(false); // Initial-band, fixed-sensing baseline service.
        bool experimentWakeReceiver = default(false); // Receive-only decoder duty cycling with a low-power marker detector. The underlying radio listens continuously.
        double wakeProbability = default(1); // Detection probability conditional on receiving a valid private wake marker.
        double awakeDuration @unit(s) = default(7s); // Hold the decoder awake for this long from each detection.
        double falseWakeTime @unit(s) = default(-1s); // Inject one spurious detector event. -1 s disables it.
        double detectorPower @unit(W) = default(1mW); // Synthetic total receiver power during decoder sleep.
        double awakePower @unit(W) = default(100mW); // Synthetic total receiver power while decoding.
        double decoderStartup @unit(s) = default(0s); // Time from cold detection until a whole frame can be decoded.
        double startupPower @unit(W) = default(100mW); // Total receiver power during decoder startup.
        string decoderBatteryModule = default(""); // Optional EP battery used by the decoder load. Empty assumes unlimited energy.
        @class(::inet::janus::JanusMac);
        @display("i=maritime/tdma_mac");
        @signal[channelPower](type=double); // Average in-band noise and interference power in watts for an observation window.
        @signal[energyBusy](type=bool); // Whether the measured power exceeded the sensing threshold.
        @signal[accessBusy](type=bool); // Whether energy detection or an overlapping occupancy interval blocked access.
        @signal[backgroundEstimate](type=double); // Adaptive estimate of linear background power in watts.
        @signal[packetDropped](type=inet::Packet); // Packet discarded by the JANUS access procedure.
        @signal[singleRepeatOutcome](type=long); // Repeat result code in order from zero for sent, emergency, unavailable, busy or missing.
        @signal[experimentWake](type=long); // Detector outcome, 0 missed, 1 detected, 2 spurious.
        @signal[decoderPower](type=double); // Total receiver demand in watts, including detector and startup.
        @statistic[experimentWake](record=vector?);
        @statistic[channelPower](source=channelPower; unit=W; record=vector,mean); // Average in-band noise and interference power in watts for an observation window.
        @statistic[energyBusy](source=energyBusy; record=vector,sum); // Whether the measured power exceeded the sensing threshold.
        @statistic[accessBusy](source=accessBusy; record=vector,sum); // Whether energy detection or an overlapping occupancy interval blocked access.
        @statistic[backgroundEstimate](source=backgroundEstimate; unit=W; record=vector?); // Adaptive estimate of linear background power in watts.
        @statistic[packetDropped](source=packetDropped; record=count); // Packet discarded by the JANUS access procedure.
    gates:
        input packetIn @labels(pull); // Logical JANUS messages for transmission.
        output packetOut; // Decoded JANUS messages for the receiving application.
        input radioIn; // Incoming packets from the radio.
        output radioOut; // Packets submitted for radio transmission.
}
