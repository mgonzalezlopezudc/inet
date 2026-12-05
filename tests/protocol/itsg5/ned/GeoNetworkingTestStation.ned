// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.protocoltest.itsg5;

import inet.linklayer.ieee80211.ItsG5Interface;
import inet.mobility.static.StationaryMobility;
import inet.networklayer.common.InterfaceTable;
import inet.networklayer.geonetworking.GeoNetworking;
import inet.networklayer.geonetworking.ItsPosition;
import inet.transportlayer.btp.Btp;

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
        bool btpEnabled = default(false);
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
        otherEndpoint: GeoNetworkingTestEndpoint if btpEnabled;
        btp: Btp if btpEnabled {
            localPorts = [2001, 2002];
        }
    connections allowunconnected:
        endpoint.out --> router.upperLayerIn if !btpEnabled;
        router.upperLayerOut --> endpoint.in if !btpEnabled;
        endpoint.out --> btp.upperLayerIn++ if btpEnabled;
        otherEndpoint.out --> btp.upperLayerIn++ if btpEnabled;
        endpoint.in <-- btp.upperLayerOut++ if btpEnabled;
        otherEndpoint.in <-- btp.upperLayerOut++ if btpEnabled;
        btp.lowerLayerOut --> router.upperLayerIn if btpEnabled;
        router.upperLayerOut --> btp.lowerLayerIn if btpEnabled;
        router.lowerLayerOut --> wlan.upperLayerIn;
        wlan.upperLayerOut --> router.lowerLayerIn;
}
