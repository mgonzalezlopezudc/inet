//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_GEONETWORKINGAREA_H
#define __INET_GEONETWORKINGAREA_H

#include "inet/networklayer/geonetworking/GeoNetworkingBasicHeader_m.h"

namespace inet {

class GeoCoord;

/**
 * Evaluates whether a local tangent-plane offset lies inside an oriented GeoNetworking area.
 *
 * Implements ETSI TS 103 899 clauses 4 and 5 for circular, rectangular, and
 * elliptical destination areas with azimuth measured clockwise from north.
 *
 * @param area GeoNetworking destination area descriptor.
 * @param east Eastward offset from the area center in meters.
 * @param north Northward offset from the area center in meters.
 * @return True if (@p east, @p north) lies inside or on the boundary of @p area.
 */
INET_API bool isInsideGeoNetworkingArea(const GeoNetworkingArea& area, double east, double north);

/**
 * Evaluates whether a WGS-84 geographic coordinate lies inside an oriented GeoNetworking area.
 *
 * Projects @p target onto the local ENU tangent plane centered at @p area and
 * delegates to isInsideGeoNetworkingArea().
 *
 * @param area GeoNetworking destination area descriptor.
 * @param target Target geographic coordinate.
 * @return True if @p target lies in the same hemisphere and inside @p area.
 */
INET_API bool isInsideOrientedGeoNetworkingArea(const GeoNetworkingArea& area, const GeoCoord& target);

} // namespace inet

#endif
