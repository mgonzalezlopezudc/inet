//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211.itsg5;

import inet.common.SimpleModule;

// IEEE 802.11 NGV channel busy percentage over a fixed 100 ms window.
simple ItsG5RadioEnvironmentMeasurement extends SimpleModule
{
    parameters:
        string radioModule = default("^.radio");
        @class(ItsG5RadioEnvironmentMeasurement);
        @display("i=block/timer");
        @signal[channelBusyPercentage](type=long);
        @signal[localChannelBusyRatio](type=double);
        @statistic[channelBusyPercentage](record=vector);
        @statistic[localChannelBusyRatio](record=vector);
}
