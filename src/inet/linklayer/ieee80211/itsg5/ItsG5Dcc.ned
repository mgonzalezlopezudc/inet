//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211.itsg5;

import inet.common.SimpleModule;

// Local-channel DCC admission for independently initiated data exchanges.
simple ItsG5Dcc extends SimpleModule
{
    parameters:
        string radioModule = default("^.radio");
        string localBusyRatioModule = default("^.localBusyRatio");
        string globalBusyRatioModule = default("");
        @class(ItsG5Dcc);
        @display("i=block/cogwheel");
        @signal[admissionChanged](type=bool);
        @signal[effectiveChannelBusyRatio](type=double);
        @statistic[effectiveChannelBusyRatio](record=vector?);
        @signal[airtimeBudgetOverrun](type=simtime_t);
        @statistic[airtimeBudgetOverrun](record=count,vector);
}
