GeoNetworking destination areas
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Construct a ``GeoNetworkingArea`` for a GeoNetworking request or a DENM event.
For a circle, set ``distanceA`` to the radius and leave the default circle shape,
``distanceB = 0`` and ``angle = 0``. Read the corresponding fields in
``GeoNetworkingInd`` when inspecting a received destination.

For a rectangle or ellipse, set the shape and both half-axes in metres. Use an
azimuth in whole degrees clockwise from geographic north. The geographic centre
uses the existing 1/10 microdegree units. At the packet layer, the Common Header
subtype identifies the shape and the GBC Extended Header exposes the individual
wire fields, including ``distanceA`` in place of the old circle radius member.

The ``DenmEventSource.radius`` parameter still sets the circle radius. Use
``destinationShape``, ``distanceA``, ``distanceB`` and ``azimuth`` for an oriented
area.
