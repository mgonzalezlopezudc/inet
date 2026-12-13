//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.flexray;

import inet.common.SimpleModule;
import inet.linklayer.flexray.contract.IFlexRayHost;

// Host program for the FlexRay passive bus and active star examples.
simple FlexRayDemoApp extends SimpleModule like IFlexRayHost
{
    parameters:
        string configurationModule = default(parent.configurationPath);
        string nodeName = default(parent.nodeName);
        xml traffic = default(xml("<traffic/>"));
        xml reception = default(xml("<reception/>")); // Optional <stream receptionPolicy="independent|latestValue"/>
        string channels @enum("A", "B", "AB") = default(parent.hasChannelA ? (parent.hasChannelB ? "AB" : "A") : "B");
        string wakeupChannels @enum("", "A", "B", "AB", "BA") = default("");
        bool initiallyAwake = default(parent.initiallyAwake);
        bool coldstarter = default(false);
        double runAt @unit(s);
        int staticSlot = default(0); // Zero disables the periodic static buffer.
        string staticChannels @enum("A", "B", "AB") = default("A");
        double staticWriteInterval @unit(s) = default(5ms);
        int dynamicSlot = default(0); // Zero disables the periodic dynamic buffer.
        string dynamicChannels @enum("A", "B", "AB") = default("A");
        int dynamicCycleRepetition = default(8);
        double dynamicWriteInterval @unit(s) = default(40ms);
        @class(::inet::flexray::FlexRayDemoApp);
        @display("i=block/app");
        @signal[runIssued](type=long);
        @signal[remoteWakeupChannel](type=long);
        @signal[wakeupCompletedChannel](type=long);
        @signal[receivedOnA](type=long);
        @signal[receivedOnB](type=long);
        @signal[applicationEvent](type=inet::flexray::FlexRayApplicationEvent);
        @statistic[runIssued](record=vector);
        @statistic[remoteWakeupChannel](record=vector);
        @statistic[wakeupCompletedChannel](record=vector);
        @statistic[receivedOnA](record=count,vector);
        @statistic[receivedOnB](record=count,vector);
    gates:
        input flexrayIn;
        output flexrayOut;
}
