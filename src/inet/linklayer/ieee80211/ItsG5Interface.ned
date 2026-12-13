//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211;

import inet.linklayer.ieee80211.itsg5.ItsG5LocalBusyRatio;
import inet.linklayer.ieee80211.itsg5.ItsG5Dcc;
import inet.linklayer.ieee80211.itsg5.ItsG5RadioEnvironmentMeasurement;

//
// ETSI EN 303 797 V2.1.1 ITS-G5 wireless network interface on a fixed 10 MHz channel.
//
// Extends ~Ieee80211Interface for operation outside the context of a BSS (OCB)
// in the 5.9 GHz band using ~Ieee80211MgmtOcb (with no management agent) and
// ~Ieee80211ScalarRadio configured for a 10 MHz channel. Use with a compatible
// scalar IEEE 802.11 radio medium such as ~Ieee80211ScalarRadioMedium.
//
// The `profile` parameter selects between the two ETSI access profiles:
//
// - Profile 1: legacy IEEE 802.11p (`opMode = "p"`, default 6 Mbps), ~Ieee80211LlcLpd,
//   ~Ieee80211Mac, ~QosRateSelection, and ~ItsG5LocalBusyRatio for channel busy
//   ratio sensing.
// - Profile 2: IEEE 802.11bd NGV (`opMode = "bd"`, default 6.5 Mbps), ~ItsG5Llc,
//   ~ItsG5Mac, ~ItsG5RateSelection, and ~ItsG5RadioEnvironmentMeasurement for
//   channel busy percentage and ratio sensing.
//
// When `dccEnabled` is true, an ~ItsG5Dcc submodule is instantiated and wired as
// the HCF data admission module to enforce Decentralized Congestion Control.
//
// @see ~ItsG5Dcc, ~ItsG5Llc, ~ItsG5Mac, ~ItsG5LocalBusyRatio, ~ItsG5RadioEnvironmentMeasurement, ~ItsStation
//
module ItsG5Interface extends Ieee80211Interface
{
    parameters:
        int profile = default(1); // ETSI ITS-G5 access profile: 1 for IEEE 802.11p or 2 for IEEE 802.11bd NGV.
        int channelNumber = default(4); // Fixed channel index within the 5.9 GHz band (index 4 is centered at 5.900 GHz).
        bool dccEnabled = default(true); // Enables the ~ItsG5Dcc transmit admission gate when true.
        opMode = this.profile == 1 ? "p" : "bd"; // IEEE 802.11 PHY/MAC operating mode derived from `profile`.
        bitrate = default(this.profile == 1 ? 6Mbps : 6.5Mbps); // Default data bitrate for the selected access profile.
        mgmt.typename = "Ieee80211MgmtOcb";
        agent.typename = "";
        llc.typename = this.profile == 1 ? "Ieee80211LlcLpd" : "ItsG5Llc";
        mac.typename = this.profile == 1 ? "Ieee80211Mac" : "ItsG5Mac";
        mac.modeSet = this.opMode;
        mac.qosStation = true;
        mac.hcf.isBlockAckSupported = false;
        mac.hcf.dataAdmissionModule = this.dccEnabled ? absPath(".dcc") : "";
        mac.hcf.rateSelection.typename = this.profile == 1 ? "QosRateSelection" : "ItsG5RateSelection";
        mac.hcf.originatorMacDataService.msduAggregationPolicy.typename = "";
        mac.hcf.originatorMacDataService.mpduAggregationPolicy.typename = "";
        mac.hcf.originatorMacDataService.fragmentationPolicy.typename = "";
        radio.typename = "Ieee80211ScalarRadio";
        radio.bandName = "5.9 GHz";
        radio.channelNumber = this.channelNumber;
        radio.receiver.bandwidth = 10MHz;
        @class(ItsG5Interface);
    submodules:
        localBusyRatio: ItsG5LocalBusyRatio if profile == 1 {
            parameters:
                radioModule = "^.radio";
                @display("p=500,400");
        }
        radioEnvironmentMeasurement: ItsG5RadioEnvironmentMeasurement if profile == 2 {
            parameters:
                radioModule = "^.radio";
                @display("p=500,400");
        }
        dcc: ItsG5Dcc if dccEnabled {
            parameters:
                radioModule = "^.radio";
                localBusyRatioModule = parent.profile == 1 ? "^.localBusyRatio" : "^.radioEnvironmentMeasurement";
                @display("p=500,300");
        }
}
