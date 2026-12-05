//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.networklayer.geonetworking;

import inet.common.SimpleModule;

// An unsigned ETSI GeoAdhoc router with one fixed ITS-G5 interface.
simple GeoNetworking extends SimpleModule
{
    parameters:
        string positionModule = default("^.position");
        string interfaceModule = default("^.wlan");
        int stationType = default(5);
        bool mobile = default(true);
        bool beaconEnabled @mutable = default(true);
        double beaconInterval @unit(s) = default(3s);
        double beaconJitter @unit(s) = default(this.beaconInterval / 4);
        double locationLifetime @unit(s) = default(20s);
        double maxAreaKm2 = default(10); // Maximum circular destination area in square kilometers.
        double maxPacketDataRate @unit(Bps) = default(100000Bps);
        int maxForwardingBufferBytes @unit(B) = default(1024kB);
        @class(GeoNetworking);
        @display("i=block/network2");
        @signal[packetDropped](type=inet::Packet);
    gates:
        input upperLayerIn;
        output upperLayerOut;
        input lowerLayerIn;
        output lowerLayerOut;
}
