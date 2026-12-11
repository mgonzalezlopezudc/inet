// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.linklayer.janus;

import inet.common.SimpleModule;

// Half-duplex JANUS access with fixed or adaptive in-band background estimation.
simple JanusMac extends SimpleModule
{
    parameters:
        string radioModule = default("^.radio");
        double backgroundPower @unit(W) = default(1pW); // Fixed in-band background estimate for carrier sensing. Match it to the scenario's acoustic noise.
        string backgroundEstimationMode @enum("fixed","adaptive") = default("fixed");
        bool singleRepeatService = default(false); // Initial-band, fixed-sensing baseline service.
        @class(::inet::janus::JanusMac);
        @display("i=block/layer");
        @signal[channelPower](type=double);
        @signal[energyBusy](type=bool);
        @signal[accessBusy](type=bool);
        @signal[backgroundEstimate](type=double);
        @signal[packetDropped](type=inet::Packet);
        @signal[singleRepeatOutcome](type=long);
        @statistic[channelPower](source=channelPower; unit=W; record=vector,mean);
        @statistic[energyBusy](source=energyBusy; record=vector,sum);
        @statistic[accessBusy](source=accessBusy; record=vector,sum);
        @statistic[backgroundEstimate](source=backgroundEstimate; unit=W; record=vector?);
        @statistic[packetDropped](source=packetDropped; record=count);
    gates:
        input packetIn @labels(pull);
        output packetOut;
        input radioIn;
        output radioOut;
}
