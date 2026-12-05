//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.TagBase;
import inet.networklayer.geonetworking.GeoNetworkingBasicHeader;

namespace inet;

class GeoNetworkingReq extends TagBase
{
    GeoNetworkingNextHeader nextHeader = GEO_NETWORKING_ANY;
    uint8_t trafficClass = 0;
    simtime_t lifetime = 60;
    bool geoBroadcast = false;
    GeoNetworkingCircularArea destination;
    bool storeCarryForward = false;
    uint8_t hopLimit = 10;
}

class GeoNetworkingInd extends TagBase
{
    GeoNetworkingNextHeader nextHeader;
    uint8_t trafficClass;
    simtime_t remainingLifetime;
    GeoNetworkingLongPositionVector sourcePosition;
    bool geoBroadcast = false;
    GeoNetworkingCircularArea destination;
    uint8_t remainingHopLimit = 1;
}
