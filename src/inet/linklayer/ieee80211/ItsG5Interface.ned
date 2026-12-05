//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.ieee80211;

import inet.linklayer.ieee80211.itsg5.ItsG5LocalBusyRatio;

// ETSI EN 303 797 V2.1.1 profile 1 access on a fixed 10 MHz channel.
// Use with a compatible scalar IEEE 802.11 radio medium.
module ItsG5Interface extends Ieee80211Interface
{
    parameters:
        int channelNumber = default(4); // Band-local index. Index 4 is centered at 5.900 GHz.
        opMode = "p";
        bitrate = default(6Mbps);
        mgmt.typename = "Ieee80211MgmtOcb";
        agent.typename = "";
        llc.typename = "Ieee80211LlcLpd";
        mac.typename = "Ieee80211Mac";
        mac.modeSet = "p";
        mac.qosStation = true;
        mac.hcf.isBlockAckSupported = false;
        mac.hcf.originatorMacDataService.msduAggregationPolicy.typename = "";
        mac.hcf.originatorMacDataService.mpduAggregationPolicy.typename = "";
        radio.typename = "Ieee80211ScalarRadio";
        radio.bandName = "5.9 GHz";
        radio.channelNumber = this.channelNumber;
        radio.receiver.bandwidth = 10MHz;
        @class(ItsG5Interface);
    submodules:
        localBusyRatio: ItsG5LocalBusyRatio {
            parameters:
                radioModule = "^.radio";
                @display("p=500,400");
        }
}
