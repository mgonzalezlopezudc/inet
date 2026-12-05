//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.protocoltest.wifi;

import inet.linklayer.contract.IWirelessInterface;
import inet.mobility.static.StationaryMobility;
import inet.networklayer.common.InterfaceTable;
import inet.protocoltest.Ieee80211ScalarTapRadioMedium;
import inet.protocoltest.ProtocolTester;

simple OcbTestEndpoint
{
    parameters:
        @class(OcbTestEndpoint);
        @signal[packetReceivedFromLower](type=inet::Packet);
    gates:
        input in;
        output out;
}

module OcbTestStation
{
    parameters:
        @networkNode;
        wlan.interfaceTableModule = absPath(".interfaceTable");
        wlan.radio.antenna.mobilityModule = "^.^.^.mobility";
    submodules:
        mobility: StationaryMobility;
        interfaceTable: InterfaceTable;
        wlan: <default("Ieee80211Interface")> like IWirelessInterface;
        endpoint: OcbTestEndpoint;
    connections allowunconnected:
        endpoint.out --> wlan.upperLayerIn;
        wlan.upperLayerOut --> endpoint.in;
}

network OcbTestNetwork
{
    submodules:
        radioMedium: Ieee80211ScalarTapRadioMedium;
        tester: ProtocolTester;
        sender: OcbTestStation;
        receiver: OcbTestStation;
        peer: OcbTestStation;
}
