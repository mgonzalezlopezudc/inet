// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.protocoltest.itsg5;

import inet.linklayer.ieee80211.ItsG5Interface;
import inet.mobility.static.StationaryMobility;
import inet.networklayer.common.InterfaceTable;
import inet.networklayer.geonetworking.GeoNetworking;
import inet.networklayer.geonetworking.ItsPosition;

simple GeoNetworkingTestEndpoint
{
    @signal[packetReceivedFromLower](type=inet::Packet);
    gates:
        input in;
        output out;
}

module GeoNetworkingTestStation
{
    parameters:
        @networkNode;
    submodules:
        mobility: StationaryMobility;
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
        endpoint: GeoNetworkingTestEndpoint;
    connections allowunconnected:
        endpoint.out --> router.upperLayerIn;
        router.upperLayerOut --> endpoint.in;
        router.lowerLayerOut --> wlan.upperLayerIn;
        wlan.upperLayerOut --> router.lowerLayerIn;
}
