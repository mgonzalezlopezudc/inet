//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.networklayer.geonetworking;

import inet.common.SimpleModule;

//
// Shares the node's geographic position, kinematics, and ITS time origin.
//
// Bridges an INET ~IMobility module and an ~IGeographicCoordinateSystem to
// provide WGS-84 coordinates, horizontal speed, true-north heading, scene
// transformations, and TAI `TimestampIts` millisecond timestamps for both
// ~GeoNetworking and ITS facilities services (~CamService, ~DenmService).
//
// @see ~GeoNetworking, ~CamService, ~DenmService, ~IMobility, ~IGeographicCoordinateSystem
//
simple ItsPosition extends SimpleModule
{
    parameters:
        string mobilityModule = default("^.mobility"); // Module path to the node's ~IMobility module supplying scene position and velocity.
        string coordinateSystemModule = default("^.^.coordinateSystem"); // Module path to the ~IGeographicCoordinateSystem converting between scene and WGS-84 coordinates.
        int epochMilliseconds = default(0); // Nonnegative TAI milliseconds elapsed since the ITS epoch (2004-01-01T00:00:00Z) at simulation time `t = 0`.
        @signal[positionSampledX](type=double); // Scene x coordinate (m) read from mobility during sample().
        @class(ItsPosition);
        @display("i=misc/globe");
}
