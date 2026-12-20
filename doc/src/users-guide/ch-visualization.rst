.. _ug:cha:visualization:

Visualization
=============

.. _ug:sec:visualization:overview:

Overview
--------

The INET Framework is capable of visualizing a wide range of events and
conditions in the network: packet drops, data link connectivity, wireless signal
path loss, transport connections, routing table routes, and many more.
Visualization is implemented as a collection of configurable INET modules that
can be added to simulations at will.

.. _ug:sec:visualization:maritime:

Vessel tracks and received positions
-------------------------------------

In ``showcases/ais/vesselmobility``, run ``TrackedOpposingTraffic``
in Qtenv. Start with the vessel's current position and compare it with
the last report at shore. The trail follows motion in the simulation.
The shore estimate can lag after a turn or grow stale during an outage.
Use :ned:`AisVesselTooltipVisualizer` with the receiver whose knowledge
you want to display. In this example the visualizer and ships are
siblings.

.. code-block:: ned

   vesselTooltipVisualizer: AisVesselTooltipVisualizer {
       parameters:
           vesselModuleVector = "ship";
           receiverReportingModule = "^.shore.reporting";
   }

The network fixes those two parameters in NED. The tracking
configuration also enables the shore tracker and sets
``*.vesselTooltipVisualizer.trackerModule = "^.shore.tracker"``
in the INI file. For a geographic chart, use
``inet --release -u Qtenv -i images -c SyntheticTraffic -r 0`` in
``examples/mobility/maritime``. The local image path supplies the
chart. The INET image path supplies the ship icons. Set the mobility
module's ``updateDisplayStringIconRotation`` to rotate the bow with
orientation. Read distances from mobility coordinates because the
symbols keep a fixed size on screen.

.. figure:: maritime/chart.svg
   :width: 100%
   :alt: The cargo ship heads northwest and the tanker southeast, then both dwell.

   The last two fixes are at the same point on each track. The
   overlapping positions represent three minutes without motion.
   The :docs:`chart exercise <showcases/ais/chart/doc/index.html>`
   works through the first leg from the actual geographic fixes.

.. _ug:sec:visualization:maritime-osg:

Following an underwater vehicle in 3D
-------------------------------------

Use :ned:`MaritimeOsgVisualizer` to see the positions of ships, buoys,
vehicles and instruments in the same water column. It reads simulated
mobility. A vehicle remains visible during a radio outage as long as
it stays inside the survey. To see the position known to a remote
station, use the :ref:`received reports <ug:sec:visualization:maritime>`
instead.

Try the :docs:`ocean survey <showcases/maritime-osg-underwater/doc/index.html>`
first. Enable ``MaritimeOsgShowcase`` with its dependencies and rebuild
INET with an OSG-enabled OMNeT++. Run the following in
``showcases/maritime-osg-underwater`` and select **3D scene** in Qtenv.

.. code-block:: shell

   inet --release -u Qtenv -c Dive -r 0

The first five seconds take you from the overview to the vehicle.
Drag to orbit it and use the wheel to zoom. The number beside the
name is depth in metres. To compare the same motion in two dimensions,
open the :docs:`canvas survey <showcases/visualizer/canvas/maritime/doc/index.html>`.

Add a survey to an existing network
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

For a network of your own, enable ``VisualizationOsg``. Give the scene
one owner. If another visualizer already creates the OSG scene, remove
that scene owner or choose a separate ``visualizationTargetModule``.
Import the type in the NED file and add the submodule alongside the
nodes. For example, this fragment assumes an existing vehicle called
``auv`` with a child named ``mobility``.

.. code-block:: ned

   import inet.visualizer.osg.scene.MaritimeOsgVisualizer;

   // Add this declaration under submodules in the existing network.
   visualizer: MaritimeOsgVisualizer;

.. code-block:: ini

   *.visualizer.vehicleFilter = "**.auv.mobility"
   *.visualizer.minX = 0m
   *.visualizer.minY = 0m
   *.visualizer.extentX = 300m
   *.visualizer.extentY = 300m
   *.visualizer.surfaceZ = 0m
   *.visualizer.depth = 120m
   *.visualizer.startWithOverview = true
   *.visualizer.followMobility = "^.auv.mobility"
   *.visualizer.approachTime = 5s
   *.visualizer.eyeX = 8m
   *.visualizer.eyeY = -38m
   *.visualizer.eyeZ = 3m

By default the parent network supplies both the OSG canvas and the
mobility notifications. Change ``visualizationSubjectModule`` to select
a smaller subtree. The four filters match full paths of mobility
modules in that subtree. The first match wins, in this order.

.. list-table::
   :header-rows: 1

   * - Parameter
     - Default pattern
     - Symbol
   * - ``vesselFilter``
     - ``**.vessel[*].mobility``
     - Ship
   * - ``buoyFilter``
     - ``**.buoy[*].mobility``
     - Surface buoy
   * - ``vehicleFilter``
     - ``**.vehicle[*].mobility``
     - Submersible
   * - ``sensorFilter``
     - ``**.sensor[*].mobility``
     - Seabed instrument

The example changes the vehicle pattern for a single node. For an
array, use ``"**.auv[*].mobility"`` and follow one concrete instance
such as ``"^.auv[0].mobility"``. Paths starting with ``^`` go up one
level from the visualizer. The tracked module must implement
``IMobility`` and match a role filter.

Set the water column and the camera
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The horizontal ranges start at ``minX`` and ``minY`` and extend by
``extentX`` and ``extentY``. The vertical range runs from
``surfaceZ - depth`` to ``surfaceZ``, including both boundaries. All
three dimensions must be positive. With the settings above, a vehicle
at (66, 93, −43) m appears at a depth of 43 m. Set the mobility model
to use three-dimensional positions. Leaving the volume hides the
contact and clears its trail. Re-entry starts a new trail.

.. figure:: maritime/survey-camera.svg
   :width: 100%
   :alt: Seen from above the camera is 8 m along x and 38 m back along y from the vehicle. It sits 3 m above the vehicle.

   Where would the camera be if the vehicle were at its starting
   point after the approach? Add the eye offset to the vehicle
   position to get (74, 55, −40) m. The camera is underwater even
   though its vertical offset is positive.

* For a fixed cutaway, set ``startWithOverview = true`` and leave
  ``followMobility`` empty. The volume dimensions determine the view.
* To follow a vehicle from the overview, set both as in the example.
  Use a positive ``approachTime``. The eye ends up 8 m along x,
  38 m back along y and 3 m above the vehicle in world coordinates.
* To start at your chosen offset immediately, set
  ``startWithOverview = false``. Without a tracked contact the offset
  is relative to the volume center. At least one of ``eyeX`` and
  ``eyeY`` must be nonzero.

Read motion and transmissions
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The last two distinct positions determine the heading and pitch.
Choose a mobility update interval short enough to capture turns.
``trailLength`` counts samples per contact, with 500 by default.
Values of zero or one retain only the current point, so there is no
line or direction estimate. Set ``displayLabels = false`` to hide
names and depths. A positive ``modelScale`` changes the size of the
symbols while their positions and link distances stay fixed.

To draw wavefronts, set ``*.visualizer.radioMediumModule = "^.radioMedium"``
when the radio medium is a sibling called ``radioMedium``. This requires
``PhysicalLayerWirelessCommon``. Leave the path empty for a mobility-only
scene. Each acoustic transmission draws a leading cyan-teal shell for its
start time and a softer aqua-blue trailing shell for its end time, both
clipped at the :math:`z = 0` air-water boundary with a bright surface
intersection rim. When ``radioMediumModule`` is set, three additional
parameters control reception feedback:

* ``displayReceptions`` (default ``true``) highlights receiving contacts with
  a live-anchored ring that pulses cyan during reception and turns
  emerald-green on clean decode or coral-red on a bit error.
* ``receptionPersistence`` (default ``1.5s``) sets how long a completed
  reception ring fades out.
* ``displayTicker`` (default ``true``) shows a compact lower-left HUD listing
  the last three timestamped acoustic TX, RX, and ERR events.
* ``displayLegend`` (default ``true``) shows a color-coded swatch bar in the
  lower-left HUD identifying active ``ACOUSTIC`` (turquoise), ``OPTICAL``
  (blue-green), and ``DTN CUSTODY`` (amber-gold) overlays.

Two opt-in overlays extend ``MaritimeOsgVisualizer`` for hybrid seabed-to-shore
networks without perturbing simulation outcomes:

* **Directional underwater optical beams:** Set ``opticalMediumModule`` to an
  ``OpticalRadioMedium`` (with ``opticalBeamHalfAngle``, ``opticalBeamLength``,
  and ``opticalBeamPersistence``) to render translucent blue-green cones along
  each optical transmission.
* **DTN storage beacons and transfer arcs:** Set ``displayDtnTransfers = true``
  (with ``dtnTransferPersistence``) to display amber rings and transfer arcs.
  The legend calls this overlay ``DTN CUSTODY``. A ring signals local activity
  and an arc connects a recent submission with a reception. Check the
  destination application for acceptance of a specific record.

If the shell passes too quickly, try ``*.visualizer.animationSpeed = 0.1``.
This requests 0.1 simulated seconds per animation second. Zero leaves the
speed to other components. Check application-layer delivery at the receiver
using ``packetReceived:count``.

.. _ug:sec:visualization:vdes-osg:

Watching VDES radio traffic in 3D
----------------------------------

Enable ``MaritimeOsgVdesShowcase`` and its dependencies. Run
``inet --release -u Qtenv -c Bridge -r 0`` in
``showcases/maritime-osg-vdes``. Select **3D scene** and follow
Aurora through the :docs:`North Light harbor
<showcases/maritime-osg-vdes/doc/index.html>`. The voyage report
goes to the lighthouse. Nearby radios can also receive its frames.

:ned:`VdesOsgVisualizer` extends the survey renderer with a shore
station and a radio activity display. The camera, survey bounds,
mobility filters and playback controls work as described above.
The ``sensorFilter`` selects the shore mobility and the
``vesselFilter`` selects the fleet. To customize **General**, try
these settings in the showcase INI file.

.. code-block:: ini

   [Config HarborWatch]
   *.visualizer.service = "VDE-TER"
   *.visualizer.persistence = 2s
   *.visualizer.displayLegend = true
   *.visualizer.displayTicker = true
   *.visualizer.displayOverheard = true
   *.visualizer.displayErrors = true
   *.visualizer.followMobility = "^.ship[1].mobility"

This follows Meridian. Use ``"AIS"``, ``"ASM"``, ``"VDE-TER"``, ``"VDE-SAT"``,
or ``"all"`` to select the paths. When ``"VDE-SAT"`` or ``"all"`` is active in
a LEO satellite scenario (such as
:docs:`VDE-SAT LEO Constellation Pass Handover <showcases/vdes/constellation/doc/index.html>`),
``VdesOsgVisualizer`` draws elevated satellite sky arcs and tracks pass
handovers across multiple satellites. The legend counts every transmission
even if its service is hidden, and ``displayTicker`` adds a live three-line
message log above the counters. A ring marks a transmission start and tracks
the moving vessel. A directed arc with a midpoint arrowhead marks a completed
radio reception; both endpoints stay anchored to the moving contacts across
``persistence``. For VDE-TER, data fragments arch higher and brighter than
control frames (bulletins, grants, and acknowledgments), addressed unicast
deliveries shine at full brightness while overheard unicast receptions are
dimmed (controlled by ``displayOverheard``), and frames with bit errors are
drawn in coral-red instead of being hidden (controlled by ``displayErrors``).
Each new frame on the same directed path restarts the positive persistence
interval. The renderer draws no acoustic shells. Use the receiver's
application log to confirm that the complete segment arrived.

.. _ug:sec:visualization:network-communication:

Visualizing Network Communication
---------------------------------

.. _ug:sec:visualization:packet-drops:

Visualizing Packet Drops
~~~~~~~~~~~~~~~~~~~~~~~~

Several network problems manifest themselves as excessive packet drops, such as
poor connectivity, congestion, or misconfiguration. Visualizing packet drops
helps in identifying such problems in simulations and reduces time spent on
debugging and analysis. Poor connectivity in a wireless network can cause
senders to drop unacknowledged packets after the retry limit is exceeded.
Congestion can cause queues to overflow in a bottleneck router, resulting in
packet drops.

Packet drops can be visualized by including a :ned:`PacketDropVisualizer` module
in the simulation. The :ned:`PacketDropVisualizer` module indicates packet drops
by displaying an animation effect at the node where the packet drop occurs. In
the animation, a packet icon gets thrown out from the node icon and fades away.

The visualization of packet drops can be enabled with the visualizer's
:par:`displayPacketDrops` parameter. By default, packet drops at all nodes are
visualized. This selection can be narrowed with the :par:`nodeFilter`,
:par:`interfaceFilter`, and :par:`packetFilter` parameters.

One can click on the packet drop icon to display information about the packet
drop in the inspector panel.

Packets are dropped for the following reasons:

- Queue overflow

- Retry limit exceeded

- Unroutable packet

- Network address resolution failed

- Interface down

.. _ug:sec:visualization:transport-path-activity:

Visualizing Transport Path Activity
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

With INET simulations, it is often useful to be able to visualize
network traffic. INET provides several visualizers for this task,
operating at various levels of the network stack. One of such
visualizers is :ned:`TransportRouteVisualizer` that provides graphical
feedback about transport layer traffic.

:ned:`TransportRouteVisualizer` visualizes traffic that passes through
the transport layers of two endpoints. Adding an
:ned:`IntegratedVisualizer` is also an option, because it also contains
a :ned:`TransportRouteVisualizer`. Transport path activity visualization
is disabled by default, it can be enabled by setting the visualizer's
:par:`displayRoutes` parameter to true.

:ned:`TransportRouteVisualizer` observes packets that pass through the
transport layer, i.e. carry data from/to higher layers.

The activity between two nodes is represented visually by a polyline
arrow which points from the source node to the destination node.
:ned:`TransportRouteVisualizer` follows packets throughout their path so
that the polyline goes through all nodes which are the part of the path
of packets. The arrow appears after the first packet has been received,
then gradually fades out unless it is reinforced by further packets.
Color, fading time and other graphical properties can be changed with
parameters of the visualizer.

By default, all packets and nodes are considered for the visualization.
This selection can be narrowed with the visualizer's :par:`packetFilter` and
:par:`nodeFilter` parameters.

.. _ug:sec:visualization:network-path-activity:

Visualizing Network Path Activity
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Network layer traffic can be visualized by including a
:ned:`NetworkRouteVisualizer` module in the simulation. Adding an
:ned:`IntegratedVisualizer` module is also an option, because it also
contains a :ned:`NetworkRouteVisualizer` module. Network path activity
visualization is disabled by default, it can be enabled by setting the
visualizer's :par:`displayRoutes` parameter to true.

:ned:`NetworkRouteVisualizer` currently observes packets that pass
through the network layer (i.e. carry data from/to higher layers), but
not those that are internal to the operation of the network layer
protocol. That is, packets such as ARP, although potentially useful,
will not trigger the visualization.

The activity between two nodes is represented visually by a polyline
arrow which points from the source node to the destination node.
:ned:`NetworkRouteVisualizer` follows packet throughout its path so the
polyline goes through all nodes that are part of the packet's path. The
arrow appears after the first packet has been received, then gradually
fades out unless it is reinforced by further packets. Color, fading time
and other graphical properties can be changed with parameters of the
visualizer.

By default, all packets and nodes are considered for the visualization.
This selection can be narrowed with the visualizer's :par:`packetFilter` and
:par:`nodeFilter` parameters.

.. _ug:sec:visualization:data-link-activity:

Visualizing Data Link Activity
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Data link activity (layer 2 traffic) can be visualized by adding a
:ned:`DataLinkVisualizer` module to the simulation. Adding an
:ned:`IntegratedVisualizer` module is also an option, because it
includes a :ned:`DataLinkVisualizer` module. Data link visualization is
disabled by default, it can be enabled by setting the visualizer's
:par:`displayLinks` parameter to true.

:ned:`DataLinkVisualizer` currently observes packets that pass through
the data link layer (i.e. carry data from/to higher layers), but not
those that are internal to the operation of the data link layer
protocol. That is, frames such as ACK, RTS/CTS, Beacon or
Authentication/Association frames of IEEE 802.11, although potentially
useful, will not trigger the visualization. Visualizing such frames may
be implemented in future INET revisions.

The activity between two nodes is represented visually by an arrow that
points from the sender node to the receiver node. The arrow appears
after the first packet has been received, then gradually fades out
unless it is refreshed by further packets. The style, color, fading time
and other graphical properties can be changed with parameters of the
visualizer.

By default, all packets, interfaces and nodes are considered for the
visualization. This selection can be narrowed to certain packets and/or
nodes with the visualizer's :par:`packetFilter`, :par:`interfaceFilter`,
and :par:`nodeFilter` parameters.

.. _ug:sec:visualization:physical-link-activity:

Visualizing Physical Link Activity
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Physical link activity can be visualized by including a
:ned:`PhysicalLinkVisualizer` module in the simulation. Adding an
:ned:`IntegratedVisualizer` module is also an option, as it also contains a
:ned:`PhysicalLinkVisualizer` module. Physical link activity visualization is
disabled by default, but it can be enabled by setting the visualizer's
:par:`displayLinks` parameter to true.

:ned:`PhysicalLinkVisualizer` observes frames that pass through the physical
layer, meaning they are received correctly.

The activity between two nodes is visually represented by a dotted arrow that
points from the sender node to the receiver node. The arrow appears after the
first frame has been received and gradually fades out unless it is refreshed by
further frames. Color, fading time, and other graphical properties can be
changed with parameters of the visualizer.

By default, all packets, interfaces, and nodes are considered for the
visualization. This selection can be narrowed with the visualizer's
:par:`packetFilter`, :par:`interfaceFilter`, and :par:`nodeFilter` parameters.

.. _ug:sec:visualization:routing-tables:

Visualizing Routing Tables
~~~~~~~~~~~~~~~~~~~~~~~~~~

In a complex network topology, it is difficult to see how a packet would be
routed because the relevant data is scattered among network nodes and hidden in
their routing tables. INET contains support for visualization of routing tables
and can display routing information graphically in a concise way. Using
visualization, it is often possible to understand routing in a simulation
without looking into individual routing tables. The visualization currently
supports IPv4.

The :ned:`RoutingTableVisualizer` module (included in the network as part of
:ned:`IntegratedVisualizer`) is responsible for visualizing routing table
entries.

The visualizer basically annotates network links with labeled arrows that
connect source nodes to next hop nodes. The module visualizes those routing
table entries that participate in the routing of a given set of destination
addresses, by default the addresses of all interfaces of all nodes in the
network. That is, it selects the best (longest prefix) matching routes for all
destination addresses from each routing table and shows them as arrows that
point to the next hop. Note that one arrow might need to represent several
routing entries, for example, when distinct prefixes are routed towards the same
next hop.

Routing table entries are visually represented by solid arrows. An arrow going
from a source node represents a routing table entry in the source node's routing
table, and the endpoint node of the arrow is the next hop in the visualized
routing table entry. By default, the routing entry is displayed on the arrows in
the following format:

destination/mask -> gateway (interface)

The format can be changed by setting the visualizer's :par:`labelFormat`
parameter.

Filtering is also possible. The :par:`nodeFilter` parameter controls which
nodes' routing tables should be visualized (by default, all nodes), and the
:par:`destinationFilter` parameter selects the set of destination nodes to
consider (again, by default all nodes).

The visualizer reacts to changes, such as when a routing protocol changes a
routing entry or an IP address gets assigned to an interface by DHCP. The
visualizer automatically updates the visualizations according to the specified
filters. This is very useful for the simulation of mobile ad-hoc networks.

.. _ug:sec:visualization:displaying-ip-addresses-and-other-interface-information:

Displaying IP Addresses and Other Interface Information
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In the simulation of complex networks, it is often useful to be able to
display node IP addresses, interface names, etc. above the node icons or
on the links. For example, when automatic address assignment is used in
a hierarchical network (e.g. using :ned:`Ipv4NetworkConfigurator`),
visual inspection can help to verify that the result matches the
expectations. While it is true that addresses and other interface data
can also be accessed in the GUI by diving into the interface tables of
each node, that is tedious, and unsuitable for getting an overview.

The :ned:`InterfaceTableVisualizer` module (included in the network as
part of :ned:`IntegratedVisualizer`) displays data about network nodes'
interfaces. (Interfaces are contained in interface tables, hence the
name.) By default, the visualization is turned off. When it is enabled
using the :par:`displayInterfaceTables` parameter, the default is that
interface names, IP addresses and netmask length are displayed, above
the nodes (for wireless interfaces) and on the links (for wired
interfaces). By clicking on an interface label, details are displayed in
the inspector panel.

The visualizer has several configuration parameters. The :par:`format`
parameter specifies what information is displayed about interfaces. It
takes a format string, which can contain the following directives:

-  %N: interface name

-  %4: IPv4 address

-  %6: IPv6 address

-  %n: network address. This is either the IPv4 or the IPv6 address

-  %l: netmask length

-  %M: MAC address

-  %\: conditional newline for wired interfaces. The '\' needs to be
   escaped with another '\', i.e. '%\\'

-  %i and %s: the info() and str() functions for the networkInterface
   class, respectively

The default format string is ``"%N %\\%n/%l"``, i.e. interface name, IP
address and netmask length.

The set of visualized interfaces can be selected with the configurator's
:par:`nodeFilter` and :par:`interfaceFilter` parameters. By default, all
interfaces of all nodes are visualized, except for loopback addresses
(the default for the :par:`interfaceFilter` parameter is ``"not lo\"``.)

It is possible to display the labels for wired interfaces above the node
icons, instead of on the links. This can be done by setting the
:par:`displayWiredInterfacesAtConnections` parameter to false.

There are also several parameters for styling, such as color and font
selection.

.. _ug:sec:visualization:ieee-80211-network-membership:

Visualizing IEEE 802.11 Network Membership
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

When simulating Wi-Fi networks that overlap in space, it is difficult to see
which node is a member of which network. The membership may even change over
time. It would be useful to be able to display the SSID above node icons.

IEEE 802.11 network membership can be visualized by including an
:ned:`Ieee80211Visualizer` module in the simulation. Adding an
:ned:`IntegratedVisualizer` is also an option, as it also contains an
:ned:`Ieee80211Visualizer`. Displaying network membership is disabled by
default, but it can be enabled by setting the visualizer's
:par:`displayAssociations` parameter to true.

The :ned:`Ieee80211Visualizer` displays an icon and the SSID above network nodes
that are part of a Wi-Fi network. The icons are color-coded according to the
SSID. The icon, colors, and other visual properties can be configured via
parameters of the visualizer.

The visualizer's :par:`nodeFilter` parameter selects which nodes' memberships
are visualized. The :par:`interfaceFilter` parameter selects which interfaces
are considered in the visualization. By default, all interfaces of all nodes are
considered.

.. _ug:sec:visualization:transport-connections:

Visualizing Transport Connections
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In a large network with a complex topology, it can be difficult to determine which nodes
are communicating and if any communication is occurring at all. Visualizing transport
connections provides an easy way to obtain information about active transport connections
in the network. It allows for easy identification and differentiation of connections based
on their endpoints, providing a quick overview of the number of connections in individual
nodes and the entire network.

The :ned:`TransportConnectionVisualizer` module (also part of :ned:`IntegratedVisualizer`)
displays color-coded icons above the two endpoints of an active, established transport
layer connection. The icons appear when the connection is established and disappear when
it is closed. Multiple connections at a node result in multiple icons. Icons for the same
connection have the same color at both endpoints. Additionally, letter codes can be displayed
to help identify connections. Note that this visualizer does not display the paths of packets.
For path visualization, refer to the :ned:`TransportRouteVisualizer` covered in the
section :ref:`ug:sec:visualization:transport-path-activity`.

The visualization is disabled by default, but it can be enabled by setting the visualizer's
:par:`displayTransportConnections` parameter to true.

Connections to be visualized can be filtered using the :par:`sourcePortFilter`,
:par:`destinationPortFilter`, :par:`sourceNodeFilter`, and :par:`destinationNodeFilter`
parameters.

The icons and other visual properties can be customized using the visualizer's parameters.

.. _ug:sec:visualization:the-infrastructure:

Visualizing The Infrastructure
------------------------------

.. _ug:sec:visualization:the-physical-environment:

Visualizing the Physical Environment
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The physical environment significantly impacts the communication of wireless devices.
Objects like walls within buildings limit mobility and obstruct radio signals, often
causing packet loss. To better understand simulations, it is crucial to visualize the
physical objects present in the environment.

The visualization of physical objects is achieved using the :ned:`PhysicalEnvironmentVisualizer`
(also part of :ned:`IntegratedVisualizer`). The objects themselves are provided by the
PhysicalEnvironment module, defining their geometry, physical properties, and visual appearance
in the XML configuration of the PhysicalEnvironment module.

The two-dimensional projection of physical objects is determined by the :ned:`SceneCanvasVisualizer`
module. The default view is a top view (z-axis), but side views (x and y axes) or isometric and
orthographic projections can also be configured.

For 3D rendering using the OpenSceneGraph (OSG) library, the simulation and OMNeT++ both
need to be compiled with OSG support. The 3D view can be activated using the Qtenv toolbar.

.. _ug:sec:visualization:node-mobility:

Visualizing Node Mobility
~~~~~~~~~~~~~~~~~~~~~~~~~

In INET simulations, the movement of mobile nodes is often as important as the
communication among them. However, as mobile nodes roam, it is often difficult
to visually follow their movement. INET provides a visualizer that not only
makes visually tracking mobile nodes easier but also indicates other properties
like speed and direction.

Node mobility can be visualized by the :ned:`MobilityVisualizer` module
(included in the network as part of :ned:`IntegratedVisualizer`). By default,
mobility visualization is enabled, but it can be disabled by setting the
:par:`displayMobility` parameter to false.

By default, all mobilities are considered for the visualization. This selection
can be narrowed with the visualizer's :par:`moduleFilter` parameter.

The visualizer has several important features:

- Movement Trail: It displays a line along the recent path of movements. The
  trail gradually fades out as time passes. Color, trail length, and other
  graphical properties can be changed with parameters of the visualizer.

- Velocity Vector: Velocity is visually represented by an arrow. Its starting
  point is the node, and its direction coincides with the movement's direction.
  The arrow's length is proportional to the node's speed.

- Orientation Cone: Node orientation is represented as a 3D cone whose axis
  points along the node's facing direction, drawn as its (projected) base disc
  plus two side lines. The cone's angular width relative to a full circle is set
  by the :par:`orientationPieSize` parameter (default 0.2) and its on-screen
  radius by :par:`orientationPieRadius`. As a depth cue, the base disc is filled
  with :par:`orientationFillColorUp` when the cone points toward the viewer and
  with :par:`orientationFillColorDown` when it points away.

These features are disabled by default but can be enabled by setting the
visualizer's :par:`displayMovementTrails`, :par:`displayVelocities`, and
:par:`displayOrientations` parameters to true.

On an equirectangular world map (see :ref:`ug:sec:visualization:geographic-map`),
the velocity arrow and the orientation cone are direction indicators, and their
appearance under the map's distortion is controlled by the
:par:`velocityProjection` and :par:`orientationProjection` parameters:
``projected`` follows the full map distortion, ``trueLength`` keeps the true
length along the (sheared) map heading, and ``isometric`` preserves both true
heading and length. These parameters have no effect without a geographic
projection.

.. _ug:sec:visualization:geographic-scenarios:

Visualizing Satellite and Geographic Scenarios
----------------------------------------------

INET can run global, map-based scenarios in which network nodes (satellites,
ground stations) are positioned by geographic coordinates in a geocentric
scene (see :ned:`Wgs84EcefGeographicCoordinateSystem`). Because such a scene
spans the whole Earth, the default 2D scene view is not useful; INET provides
several dedicated canvas visualizers for these scenarios: a world map
background, a satellite visibility footprint overlay, and a sky view. They all
share a common map projection so that the nodes drawn by the ordinary
visualizers (node icons, mobility trails, etc.) line up with the map.

.. _ug:sec:visualization:geographic-map:

Visualizing the World Map
~~~~~~~~~~~~~~~~~~~~~~~~~~~

The :ned:`GeoMapCanvasVisualizer` draws a 2D world map on the canvas: a
background map image overlaid with an optional latitude/longitude graticule,
and an optional absolute UTC wall-clock in the lower-left corner. The map
image is configured with the :par:`mapImage` parameter (an image name looked
up on the image path), and the visible window is given by the
:par:`minLatitude`, :par:`maxLatitude`, :par:`minLongitude`, and
:par:`maxLongitude` parameters, sized to :par:`mapWidth` by :par:`mapHeight`
pixels. The map uses an equirectangular (plate-carrée) projection, so the
:par:`mapImage` must be an equirectangular rendering of that window. The
wall-clock is enabled by setting the :par:`epoch` parameter to the absolute
UTC time (ISO-8601) that corresponds to simulation time zero.

Crucially, this visualizer also configures the shared canvas projection from
the same window, so that every other canvas visualizer that draws scene
coordinates — the node icons of the :ned:`NetworkNodeVisualizer`, the markers,
movement trails, velocity and orientation indicators of the
:ned:`MobilityVisualizer`, and the footprint overlay below — appears at the
correct place on the map. The map visualizer itself does not draw any per-node
markers.

When the window covers only part of the globe (a regional map), the
:par:`clipFigures` parameter (enabled by default) clips those other visualizers'
figures — node icons, mobility markers and trails, links, and routes — to the
map area, so nothing is drawn projected outside the visible window.

.. _ug:sec:visualization:geographic-horizon:

Visualizing Satellite Visibility Footprints
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The :ned:`GeoHorizonCanvasVisualizer` draws the visibility footprint of each
tracked node on the map: the area on the Earth's surface from which the node
is seen at or above a configurable elevation angle. This is the region within
which a satellite is in view of a ground station. The footprint is recomputed
every refresh from the node's current position.

The nodes to track are selected with the :par:`moduleFilter` parameter, and
their geographic positions are computed through the geocentric/ECEF coordinate
system given by :par:`coordinateSystemModule`. The visualizer takes its map
window from the map visualizer named by its :par:`mapVisualizer` parameter, so
the footprint automatically lines up with the background and needs no separate
window configuration. The minimum elevation angle is set with :par:`elevationMask`.

.. _ug:sec:visualization:sky-view:

Visualizing the Sky View
~~~~~~~~~~~~~~~~~~~~~~~~~~

The :ned:`GeoSkyViewCanvasVisualizer` draws an azimuth/elevation polar
plot, the "sky view", for each observer node, showing where the target
nodes currently are in the observer's sky. By default the plots are tiled in a
grid below the map, each with the observer's name as its title; with finite
:par:`plotOffsetX` and :par:`plotOffsetY` each plot is drawn next to its
observer node instead. The visualizer is primarily intended for
ground stations observing satellites.

The nodes that get a plot are selected with the :par:`observerFilter`
parameter, and the nodes drawn in each plot with the :par:`targetFilter`
parameter. For every observer-target pair, the visualizer computes the
topocentric look angles (azimuth, elevation, and range) from their geographic
positions.

In the plot, the center is the zenith (90 degrees elevation) and the outer rim
is the horizon (0 degrees); North is up and East is to the right. Concentric
rings mark the elevation, the N/E/S/W cardinal directions are drawn, and the
band below the :par:`elevationMask` parameter is shaded with a translucent
mask. Each visible target is shown as a colored dot, optionally with its name
and a fading "sky trail" of its recent path; a target that drops below the
horizon is hidden.

