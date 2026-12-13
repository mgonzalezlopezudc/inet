//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211.itsg5;

import inet.common.SimpleModule;

//
// Decentralized Congestion Control (DCC) transmit-gate admission for ITS-G5.
//
// Implements ETSI EN 303 797 channel-occupancy limits and adaptive post-transmission
// off-time spacing for independently initiated data frame exchanges. Tracks completed
// radio transmissions in a 1 s sliding window against a 30 ms airtime budget and
// enforces a 4 ms per-exchange data airtime cap. When `globalBusyRatioModule` is
// configured and emits a finite value, that global ratio takes precedence over the
// local channel busy ratio; otherwise the local measurement drives the off-time.
//
// @see ~ItsG5Interface, ~ItsG5LocalBusyRatio, ~ItsG5RadioEnvironmentMeasurement, ~GeoNetworking
//
simple ItsG5Dcc extends SimpleModule
{
    parameters:
        string radioModule = default("^.radio"); // Module path to the IEEE 802.11 radio monitored for completed transmissions.
        string localBusyRatioModule = default("^.localBusyRatio"); // Module path emitting `localChannelBusyRatio` (e.g., ~ItsG5LocalBusyRatio or ~ItsG5RadioEnvironmentMeasurement).
        string globalBusyRatioModule = default(""); // Optional module path emitting `globalChannelBusyRatio` (such as ~GeoNetworking); takes precedence when finite.
        @class(ItsG5Dcc);
        @display("i=block/cogwheel");
        @signal[admissionChanged](type=bool); // Emitted when DCC admission availability or timing state changes.
        @signal[effectiveChannelBusyRatio](type=double); // Emitted whenever the effective channel busy ratio updates (global if finite, else local).
        @statistic[effectiveChannelBusyRatio](record=vector?); // Recorded time series of the effective channel busy ratio used by DCC.
        @signal[airtimeBudgetOverrun](type=simtime_t); // Emitted when a non-data transmission causes window airtime to exceed the 30 ms budget.
        @statistic[airtimeBudgetOverrun](record=count,vector); // Count and magnitude of 1 s sliding-window airtime budget overruns.
}
