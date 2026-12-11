// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.protocoltest.itsg5;

import inet.applications.its.CamService;
import inet.linklayer.ieee80211.ItsG5Interface;
import inet.mobility.static.StationaryMobility;
import inet.networklayer.common.InterfaceTable;
import inet.networklayer.geonetworking.GeoNetworking;
import inet.networklayer.geonetworking.ItsPosition;
import inet.transportlayer.btp.Btp;

simple ItsFacilitiesTestMobility extends StationaryMobility
{
    @class(ItsFacilitiesTestMobility);
}

module ItsFacilitiesTestStation
{
    parameters:
        int stationId;
        @networkNode;
    submodules:
        mobility: ItsFacilitiesTestMobility;
        interfaceTable: InterfaceTable;
        position: ItsPosition {
            mobilityModule = "^.mobility";
            coordinateSystemModule = "^.^.coordinateSystem";
        }
        wlan: ItsG5Interface {
            interfaceTableModule = absPath("^.interfaceTable");
            radio.antenna.mobilityModule = "^.^.^.mobility";
        }
        router: GeoNetworking {
            positionModule = "^.position";
            interfaceModule = "^.wlan";
        }
        btp: Btp {
            localPorts = default([2001]);
        }
        cam: CamService {
            stationId = parent.stationId;
            positionModule = "^.position";
            radioModule = "^.wlan.radio";
        }
    connections allowunconnected:
        cam.lowerLayerOut --> btp.upperLayerIn++;
        cam.lowerLayerIn <-- btp.upperLayerOut++;
        btp.lowerLayerOut --> router.upperLayerIn;
        router.upperLayerOut --> btp.lowerLayerIn;
        router.lowerLayerOut --> wlan.upperLayerIn;
        wlan.upperLayerOut --> router.lowerLayerIn;
}
