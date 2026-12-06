//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_GEONETWORKINGAREA_H
#define __INET_GEONETWORKINGAREA_H

#include "inet/networklayer/geonetworking/GeoNetworkingBasicHeader_m.h"

namespace inet {

class GeoCoord;

// Evaluate the oriented ETSI area for a point in its local geographic tangent plane.
INET_API bool isInsideGeoNetworkingArea(const GeoNetworkingArea& area, double east, double north);
INET_API bool isInsideOrientedGeoNetworkingArea(const GeoNetworkingArea& area, const GeoCoord& target);

} // namespace inet

#endif
