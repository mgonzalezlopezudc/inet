//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211.itsg5;

import inet.common.SimpleModule;

// Measures the profile 1 local channel busy ratio from received ITS-G5 signals.
// The scalar radio medium must deliver arrivals regardless of destination,
// reception outcome, or local radio mode.
simple ItsG5LocalBusyRatio extends SimpleModule
{
    parameters:
        string radioModule = default("^.radio");
        @class(ItsG5LocalBusyRatio);
        @display("i=block/timer");
        @signal[localChannelBusyRatio](type=double); // NaN denotes an unavailable measurement.
        @statistic[localChannelBusyRatio](record=vector; interpolationmode=sample-hold);
}
