Rendering a maritime survey
===========================

A single Qtenv frame may cover several changes in vehicle position.
Conversely, an orbit or a zoom can redraw the same simulated instant
many times. To preserve the path in both cases, sample the model when
it emits a signal and draw from the saved data. The
:ref:`User's Guide <ug:sec:visualization:maritime-osg>` describes the
NED parameters. Here we trace how they affect the scene.

.. figure:: maritime/survey-rendering.svg
   :width: 100%
   :alt: Mobility signals feed tracks shared by both renderers. Radio signals feed waves used only by the OSG renderer.

   The canvas and OSG visualizers inherit the same tracking code.
   Each instance stores its own samples. Only the OSG visualizer
   subscribes to the medium for wavefronts. The optional canvas
   exchange overlay listens to applications or radios on the subject.

Choose the extension point
--------------------------

Start in ``src/inet/visualizer``. The three source paths below correspond
to three different changes.

* Change how both views classify or sample a moving object in
  ``base/MaritimeVisualizerBase.cc``. For a new role, update the NED
  filter, the ``Role`` enumeration and filter initialization together.
  Check which earlier filters can also match it.
* Change how the 3D model looks in
  ``osg/scene/MaritimeOsgVisualizer.cc``. For example, to replace the
  vehicle hull, follow ``createContact()`` to ``submersible()``. Attach
  the new geometry under ``contact.pose`` with the nose along positive
  local x. The existing transform supplies scale, rotation and position.
* Change the 2D projection in
  ``canvas/scene/MaritimeCanvasVisualizer.cc``. Keep the common samples
  in three dimensions so a change of azimuth can reproject old points.

From mobility notification to rendered contact
-----------------------------------------------

At ``INITSTAGE_LOCAL``, ``VisualizerBase`` resolves the subject and
target. In a GUI run, ``MaritimeVisualizerBase`` subscribes to
``IMobility::mobilityStateChangedSignal`` and ``PRE_MODEL_CHANGE``
on the subject. The OSG subclass checks that the target canvas has
no scene and adds a transform named ``Survey`` under the simulation
scene returned by ``TopLevelScene::getSimulationScene()``.

Trace the first notification from ``OceanSurvey.vehicle[0].mobility``
in ``showcases/maritime-osg-underwater``.

1. The OSG signal handler delegates mobility events to the base.
   ``receiveSignal()`` checks the source for ``IMobility``, selects
   the first matching role and keys a ``Track`` by the source component
   ID. The display name can change without changing this key.
2. The handler reads ``getCurrentPosition()`` once. Polling mobility
   from ``refreshDisplay()`` can advance a moving model and emit new
   signals during a redraw. Keep this read in the notification handler.
3. Subtract the origin ``(minX, minY, surfaceZ)`` and divide by the
   volume dimensions, reversing the vertical sign. The starting point
   (66, 93, −43) m becomes (0.22, 0.31, 43/120). A coordinate outside
   the closed unit cube clears the sample deque. Inside, append only
   distinct consecutive samples and retain at most
   ``max(1, trailLength)``. Mark the track dirty.
4. On refresh, ``position()`` maps that sample to (−84, −57, −43) m
   in the scene. The horizontal origin is the center of the survey
   and z = 0 is the surface. Keep the camera transform separate from
   this conversion so contacts and wave origins share a frame.

For a dirty track, ``refreshDisplay()`` looks up the module by ID and
creates its ``Contact`` on demand. The group contains the pose, the
optional label and the trail. The last two samples rotate the model's
x axis into the direction of motion. The trail is a line strip through
the retained positions. Keeping it outside the pose prevents model
scaling from stretching the path. An empty track hides the group by
setting its node mask to zero.

Follow a moving target
----------------------

``updateView()`` moves the survey relative to the trackball's home
view. This leaves the user's orbit and zoom intact. Without a target
the initial translation centers the water column. During a tracked
approach the renderer interpolates the center and eye offset using
``u * u * (3 - 2 * u)``, where ``u`` is simulation time divided by
``approachTime``. The surface does not write depth during the cutaway.
At the end of the approach it resumes depth writes and the world
translates by the negative target position. If the track has no samples,
the view retains its previous transform.

Connect senders and receivers on the canvas
-------------------------------------------

In ``MaritimeCanvasVisualizer::receiveSignal()``, application mode pairs
``packetSent`` and ``packetReceived`` by packet tree ID. Radio mode pairs
``transmissionStarted`` and ``receptionEnded`` by transmission ID. The
received frame in the signal details supplies the bit error flag. A
successful radio reception can precede a destination check at the MAC.

The sender's mobility component ID links each submission to a track.
The history retains the latest sends for multiple receivers. Each
reception replaces the previous arrow for that directed pair.
``refreshExchanges()`` projects the same saved positions as the markers.
It never polls mobility or schedules animation events. The delay in the
header uses the two signal times, independent of the displayed distance.
See ``tests/module/MaritimeCanvasVisualizer_2.test`` for the one-to-five
comparison and a rotation after the sender pulse expires.

Draw a transmission
-------------------

When ``radioMediumModule`` is set, the OSG visualizer subscribes to
``IRadioMedium::signalAddedSignal`` on that medium and, when
``displayReceptions`` or ``displayTicker`` is enabled, to
``receptionStartedSignal`` and ``receptionEndedSignal`` on
``visualizationSubjectModule``. These subscriptions and handlers require
``INET_WITH_PHYSICALLAYERWIRELESSCOMMON``. The ``signalAdded`` handler copies
the transmission start time, end time, start position in scene coordinates,
and propagation speed into a ``Wave``. This snapshot keeps the center fixed as
the transmitter moves and avoids keeping a pointer to a transmission after the
callback.

On each refresh, ``updateWaves()`` computes both the leading radius
(from ``start``) and trailing radius (from ``end``). Each shell uses a GLSL
1.20 Fresnel shader that computes ``worldZ = waveCenterZ + waveRadius * gl_Vertex.z``,
discards fragments above ``z = 0``, and boosts alpha near the waterline to
form a crisp surface intersection rim. Once the trailing radius exceeds the
volume diagonal (or if speed is nonpositive), both shells are detached and the
wave is erased. Separately, ``updateReceptions()`` draws per-contact reception
halos anchored via ``contactPosition()`` (reading only from ``tracks`` so
mobility is never polled) and updates the lower-left acoustic ticker HUD.

Trace a VDES frame through the harbor
-------------------------------------

The two runnable directories are ``showcases/maritime-osg-underwater``
and ``showcases/maritime-osg-vdes``. NED package components must be
identifiers. The network declarations therefore live under
``showcases/maritime/osg/underwater`` and ``showcases/maritime/osg/vdes``.
``VdesRoadstead`` extends ``VdesHarbor`` and adds a conditional observer.
The **Reference** configuration omits that observer.

In ``visualizer/osg/scene/VdesOsgVisualizer.cc``, ``buildModel()``
reuses the vessel geometry and builds a quay and lighthouse for the
shore role. ``updateLabel()`` displays station names. Both hooks leave
the shared mobility sampling and camera transforms intact.

Follow Vega's broadcast at 60.48 s in the :docs:`VDES showcase
<showcases/maritime-osg-vdes/doc/index.html>`.

1. The visualizer listens for ``transmissionStarted`` and
   ``receptionEnded`` on the subject subtree. It identifies the service
   from the transmitter's parent radio port. A transmit event increments
   the service counter before the display filter is applied.
2. On reception, use the ``IReception`` object to find the original
   transmission and inspect the frame in the signal details. When
   ``frame->hasBitError()`` is true, the visualizer either skips it or
   records a coral-red error event when ``displayErrors`` is enabled. For
   VDE-TER frames without bit errors, ``classifyVdeTer()`` calls the pure
   const ``vdes::ter::decodeVdeTerFrames()`` helper to separate control from
   data frames and compares any unicast ``destinationId`` against the
   receiving station's ``terMac.stationId`` to dim (or hide, via
   ``displayOverheard``) overheard receptions.
3. Save the simulation time, endpoint positions, and style flags
   (``errored``, ``overheard``, ``isControl``) under a key made from the
   service and the sending and receiving station IDs. A self-pair represents
   a ring. Further frames on a path replace its previous snapshot, and
   significant events are pushed to the three-row HUD ticker. No packet or
   transmission pointer is retained.
4. ``refreshDisplay()`` draws each active path—three glow-layered
   ``GL_LINE_STRIP`` strokes plus an oriented midpoint ``osg::Cone``
   arrowhead on reception arcs—and updates ring transforms and arc vertices
   in place from ``contactPosition()`` as ships move. The screen-space legend
   and ticker stay fixed as the user orbits. ``persistence`` controls
   removal. Use ``showcases/maritime-osg-vdes/check.py`` to compare each view
   with the observer-free control, then inspect the geometry in Qtenv.

Clean up and test
-----------------

On a pre-delete notification for a tracked module, ``removeContact()``
detaches its group and the base erases the track. Deleting the
visualizer calls ``preDelete()``. The OSG subclass unsubscribes from
the surviving medium and detaches the world before the base releases
the subject subscriptions and its animation speed request.

* Run ``tests/module/MaritimeCanvasVisualizer_1.test`` for shared
  sampling changes. It rotates the canvas during a vertical dive.
  The two retained points must reproject to (116, 190) and (116, 256)
  with the marker on the latter. This test exercises the canvas path.
* For OSG changes, run the :docs:`ocean survey
  <showcases/maritime-osg-underwater/doc/index.html>` in Qtenv. Orbit during
  **Dive**, check the transition at 5 s and check the depth at 50 s.
  In **Telemetry**, pause during a wave and orbit again. The radius
  should stay constant while simulation time is stopped.
* Repeat **Telemetry** with the medium path empty. Compare the
  application counts and arrival times with the original run.
  Ordinary Cmdenv runs skip the GUI initialization, so use them as a
  reference for network behavior. Check the actual geometry in Qtenv.

Extending the 3D Scene with Opt-In Overlays
-------------------------------------------

``MaritimeOsgVisualizer`` supports four independent opt-in 3D overlays—acoustic
wavefronts (``radioMediumModule``), directional blue-green optical beam cones
(``opticalMediumModule``), BPv7 storage beacons and transfer arcs
(``displayDtnTransfers``), and live 3D ranging fix markers with estimated-to-true
error vectors (``displayRanging``)—plus a color-coded lower-left HUD swatch bar
(``displayLegend``) and three-line event ticker (``displayTicker``).

The ``DTN CUSTODY`` overlay updates the sender's ring on handoff and
submission. At reception it draws an arc from the most recent sender
if that sender differs from the receiver and the submission is still
within ``dtnTransferPersistence``. With overlapping senders, use bundle
identities in the trace to establish which transmission arrived.

.. figure:: maritime/osg-overlays-pipeline.svg
   :width: 100%
   :align: center

   Observer-only signal-to-OSG-scene-graph pipeline in ``MaritimeOsgVisualizer``.
   Every subscription and scene-graph allocation is gated on ``hasGUI()`` so
   simulation timing, packet delivery, and energy scalars remain strictly
   invariant.

.. note:: Observer-Only Invariance Contract

   Never schedule simulation events, draw from simulation RNG streams, or mutate
   protocol state inside a visualizer callback. Subscribe strictly to read-only
   signals, record display state in lightweight structs, and update OSG nodes
   exclusively inside ``refreshDisplay()``.
