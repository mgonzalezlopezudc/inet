//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.showcases.wireless.itsg5;

import inet.applications.its.ItsG5ReplayEndpoint;
import inet.linklayer.ieee80211.ItsG5Interface;
import inet.mobility.static.StationaryMobility;
import inet.networklayer.common.InterfaceTable;
import inet.physicallayer.wireless.ieee80211.packetlevel.Ieee80211ScalarRadioMedium;

module ItsG5LoadStation
{
    parameters:
        @networkNode;
    submodules:
        mobility: StationaryMobility;
        interfaceTable: InterfaceTable;
        endpoint: ItsG5ReplayEndpoint {
            radioModule = "^.wlan.radio";
            channelAccessModule = "^.wlan.mac.hcf";
        }
        wlan: ItsG5Interface {
            interfaceTableModule = absPath("^.interfaceTable");
            radio.antenna.mobilityModule = "^.^.^.mobility";
        }
    connections allowunconnected:
        endpoint.out --> wlan.upperLayerIn;
        endpoint.in <-- wlan.upperLayerOut;
}

network ItsG5Load
{
    submodules:
        radioMedium: Ieee80211ScalarRadioMedium;
        sender: ItsG5LoadStation;
        receiver: ItsG5LoadStation;
}
