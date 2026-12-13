//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211.itsg5;

import inet.common.SimpleModule;

//
// Measures IEEE 802.11 NGV channel busy percentage and ratio over 100 ms windows.
//
// Implements IEEE Std 802.11-2024 clauses 6.5.27 and 31.6 channel measurement for
// ITS-G5 profile 2 by accumulating time spent in active radio transmission or
// reception states over each 100 ms observation period. Emits both the integer
// percentage (0 to 100) and the normalized ratio in [0, 1].
//
// @see ~ItsG5Interface, ~ItsG5Dcc, ~ItsG5LocalBusyRatio
//
simple ItsG5RadioEnvironmentMeasurement extends SimpleModule
{
    parameters:
        string radioModule = default("^.radio"); // Module path to the observed IEEE 802.11 radio.
        @class(ItsG5RadioEnvironmentMeasurement);
        @display("i=block/timer");
        @signal[channelBusyPercentage](type=long); // Integer channel busy percentage [0, 100] emitted every 100 ms.
        @signal[localChannelBusyRatio](type=double); // Normalized local CBR in [0, 1] emitted every 100 ms (NaN when unavailable).
        @statistic[channelBusyPercentage](record=vector); // Recorded time series of integer channel busy percentage.
        @statistic[localChannelBusyRatio](record=vector); // Recorded time series of normalized local channel busy ratio.
}
