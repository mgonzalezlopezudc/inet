//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its;

import inet.common.SimpleModule;

//
// Scheduled traffic-event generator that triggers a stationary-vehicle DENM.
//
// At `triggerTime` (when non-negative), constructs a stationary-vehicle event at
// the configured WGS-84 coordinates and GeoBroadcast destination area (`circle`,
// `rectangle`, or `ellipse`) and submits it to the connected ~DenmService module.
//
// @see ~DenmService, ~DenmPacket, ~GeoNetworkingArea
//
simple DenmEventSource extends SimpleModule
{
    parameters:
        string denmModule = default("^.denm"); // Module path to the local ~DenmService that originates the DENM.
        double triggerTime @unit(s) = default(-1s); // Simulation time at which to trigger the event; negative values disable triggering.
        double latitude @unit(deg) = default(0deg); // Event WGS-84 latitude in degrees [-90, 90].
        double longitude @unit(deg) = default(0deg); // Event WGS-84 longitude in degrees [-180, 180].
        int radius @unit(m) = default(35m); // Circular destination area radius in meters when `destinationShape` is `"circle"`.
        string destinationShape = default("circle"); // GeoBroadcast destination area shape: `"circle"`, `"rectangle"`, or `"ellipse"`.
        int distanceA @unit(m) = default(40m); // Long half-axis in meters for `"rectangle"` or `"ellipse"` destination areas.
        int distanceB @unit(m) = default(20m); // Short half-axis in meters for `"rectangle"` or `"ellipse"` destination areas.
        int azimuth @unit(deg) = default(0deg); // Orientation of the long axis clockwise from geographic north in degrees [0, 359].
        int validity @unit(s) = default(2s); // DENM event validity duration in seconds (1..86400).
        double repetitionInterval @unit(s) = default(250ms); // Interval between repeated DENM transmissions (0 disables repetition).
        double repetitionDuration @unit(s) = default(1s); // Total duration over which DENM repetitions are sent.
        @class(DenmEventSource);
        @display("i=block/source");
}
