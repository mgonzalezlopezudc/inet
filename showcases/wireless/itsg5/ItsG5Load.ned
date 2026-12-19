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
        string osgModel = default("");
        string osgModelColor = default("");
        @networkNode;
        @display("i=automotive/realistic/vehicle;is=s");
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
    parameters:
        @display("bgb=94,140,#f4f7fa,#b8c5d0,1");
        @figure[margin](type=rectangle; pos=-24,0; size=24,140; fillColor=#f4f7fa; lineOpacity=0);
        @figure[submodules];
    submodules:
        radioMedium: Ieee80211ScalarRadioMedium {
            @display("p=44,46;is=s");
        }
        sender: ItsG5LoadStation {
            @display("i=automotive/realistic/vehicle,#e53935,65");
        }
        receiver: ItsG5LoadStation;
}
