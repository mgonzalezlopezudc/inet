ITS-G5 vehicle and roadside communication
=========================================

These showcases use a 10 MHz ITS-G5 channel at 5.900 GHz for direct
communication between vehicles and roadside stations. Follow a vehicle's
position announcements, trace a roadside warning to a geographic area,
compare the two access profiles, or measure how congestion control
changes the timing of a packet burst. The road scenarios use INET
mobility and unsigned facilities messages.

.. toctree::
   :maxdepth: 1

   cam
   denm
   profiles
   congestion

.. seealso::

   For a full-stack 3D OpenSceneGraph and Eclipse SUMO motorway interchange
   combining multi-hop rectangular DENM GeoBroadcast, closed-loop SUMO hazard
   braking, MAPEM/SPATEM ramp metering, dielectric obstacle loss, and embedded
   ``libsumo`` execution, see :doc:`../highway/doc/index`.

Run the commands in ``showcases/wireless/itsg5`` with OMNeT++ and the INET
checkout configured and INET built in debug mode. Use ``-u Qtenv`` in
place of ``-u Cmdenv`` to inspect the stations and their modules in the
graphical simulator. Results go to ``results/`` by default. TShark is
used to inspect the packet captures.

Following a packet in 2D
------------------------

Run the roadside warning and pause near 0.8 s. The ring marks the station
that issued the most recent message. An arrow appears only when a receiving
service accepts a copy. Hover over the arrow for the packet tree ID and
the submission and reception times. Copies of one submission share a tree
ID, even across forwarding hops.

.. code-block:: sh

   inet --debug -u Qtenv -c DenmGeoBroadcast -r 0

.. figure:: figures/denm-exchange.png
   :align: center
   :alt: Two orange arrows from the roadside unit show delays of 0.663 and 1.079 ms.

   One warning, two acceptances. The relay forwards the packet outside
   the destination area, so it has no acceptance arrow. See :doc:`denm`
   for the individual radio hops.

Choose ``DenmLayers`` to see why the relay has no orange arrow. The olive
links show physical reception and the cyan links show MAC delivery. A gold
ring marks the latest GeoBroadcast forwarding dispatch. The link displays
include other traffic between these stations. Use the packet captures in
:doc:`denm` to identify a specific hop.

The counters accumulate service submissions and matched receptions separately.
A repeated warning can increment the first counter without a new acceptance.
The displayed delay includes time spent waiting for transmission and any
forwarding. Arrow curvature separates messages on screen. The endpoints
follow the vehicles as they move.

Try ``CamMoving`` for teal position reports. In ``sumo/``, run
``inet --debug -u Qtenv -f intersection.ini -c IntersectionVisualized -r 0`` with
the SUMO features enabled. Blue arrows show lane maps (MAPEM) and purple
arrows show signal phase and timing (SPATEM). Try ``CorridorPriorityVisualized``
in the same INI file or ``Profile1Visualized`` in ``omnetpp.ini``. In
``highway/``, select ``HighwayEmbeddedVisualized`` and pause near 4.28 s in the
2D module view. These opt-in configurations leave module numbering in
the original SUMO experiments unchanged.

For each service, the display matches against the last 512 submissions and
shows up to eight recent origin–receiver pairs. Arrows fade over 450 ms
of simulation time (200 ms on the motorway). A loop marks endpoints whose
icons overlap. A reception requires a matching submission in the history
and an origin still present in the simulation. Removing a faded arrow
does not reduce the count. Use ``*.exchangeVisualizer.displayDelays``,
``*.exchangeVisualizer.fadeOutTime`` and ``*.exchangeVisualizer.displayExchanges``
to adjust labels, persistence and visibility. To limit one service, set
for example ``*.exchangeVisualizer.cam.maxExchanges = 4``.
The separate ``Load`` benchmark bypasses the facilities services.

3D views in Qtenv
-----------------

Build OMNeT++ with Qtenv and OpenSceneGraph, enable the INET
``ItsG5OsgShowcases`` feature, and rebuild INET. From the showcase's
``osg/`` directory, launch the moving CAM scenario and select the 3D
view in the network inspector.

.. code-block:: sh

   inet --debug -u Qtenv -c CamMoving-3D --result-dir=results/3d

Each named configuration has a corresponding ``-3D`` variant. The CAM and DENM
views animate radio transmissions. The packet captures and results show
which stations received and processed the messages.

.. figure:: media/cam-moving-3d.png
   :align: center
   :alt: Three vehicles and a roadside mast on a straight road in Qtenv 3D.

   The moving CAM scenario uses the same station positions and mobility as the canvas.

The topology figures were exported from the Qtenv network canvas at
startup. To export your own view, right-click the canvas and choose
**Export to Image**. After running the road configurations at seed set 0,
regenerate their plots by running ``python plot_itsg5.py`` in the showcase
directory. The congestion control page provides the command for its plot.

The configurations are in :download:`omnetpp.ini <../omnetpp.ini>`.
The road scenarios share :download:`ItsG5Road.ned <../ItsG5Road.ned>`
and the load replay uses :download:`ItsG5Load.ned <../ItsG5Load.ned>`.
The road plots use :download:`plot_itsg5.py <../plot_itsg5.py>`.

Tracing packet decisions
------------------------

To follow both CAM and DENM traffic, save the following as ``trace.ini``
in the showcase directory:

.. code-block:: ini

   include omnetpp.ini

   [Config Trace]
   extends = Profile1
   **.cam.cmdenv-log-level = detail
   **.denm.cmdenv-log-level = detail
   **.btp.cmdenv-log-level = detail
   **.router.cmdenv-log-level = detail
   **.wlan.dcc.cmdenv-log-level = detail
   **.wlan.mac.hcf.cmdenv-log-level = info
   **.cmdenv-log-level = off

Run the trace with event numbers, simulation times, and module paths:

.. code-block:: sh

   inet --debug -u Cmdenv -f trace.ini -c Trace -r 0 \
       --cmdenv-express-mode=false --cmdenv-event-banners=false \
       '--cmdenv-log-prefix=[%l] event=%e time=%t module=%M: '

Match ``treeId`` across layers to follow packet copies. The DENM action
identifier and reference time tie repeated submissions to the same event
and version. The GeoBroadcast source address and sequence number identify
one submission across relays. BTP, congestion samples, and packet drop
reasons appear at detail level.
