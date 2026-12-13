//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211.itsg5;

import inet.common.SimpleModule;

//
// Measures the ITS-G5 profile 1 local Channel Busy Ratio (CBR) from signal arrivals.
//
// Implements ETSI EN 303 797 profile 1 channel sensing over periodic 100 ms windows
// by tracking incoming IEEE 802.11 signals on the configured 10 MHz channel whose
// received power exceeds the -85 dBm threshold. The connected scalar radio medium
// must deliver signal arrival events regardless of destination address, reception
// outcome, or local radio mode. Emits `NaN` when the radio is off or asleep.
//
// @see ~ItsG5Interface, ~ItsG5Dcc, ~ItsG5RadioEnvironmentMeasurement
//
simple ItsG5LocalBusyRatio extends SimpleModule
{
    parameters:
        string radioModule = default("^.radio"); // Module path to the observed IEEE 802.11 scalar radio.
        @class(ItsG5LocalBusyRatio);
        @display("i=block/timer");
        @signal[localChannelBusyRatio](type=double); // Measured local CBR in [0, 1] per 100 ms window, or NaN when unavailable.
        @statistic[localChannelBusyRatio](record=vector; interpolationmode=sample-hold); // Recorded local channel busy ratio time series.
}
