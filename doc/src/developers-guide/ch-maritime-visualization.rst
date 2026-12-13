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
   subscribes to the medium.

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

Draw a transmission
-------------------

When ``radioMediumModule`` is set, the OSG visualizer subscribes to
``IRadioMedium::signalAddedSignal`` on that medium. The subscription
and handler require ``INET_WITH_PHYSICALLAYERWIRELESSCOMMON``.
The handler copies the transmission start time, its start position
in scene coordinates and the propagation speed into a ``Wave``.
This snapshot keeps the center fixed as the transmitter moves and
avoids keeping a pointer to a transmission after the callback.

On each refresh, ``updateWaves()`` computes the radius from elapsed
simulation time and propagation speed. A positive radius creates the
shell on demand. Once it exceeds the volume diagonal, the renderer
detaches the shell and erases the wave. A nonpositive speed also
discards it. The renderer never infers reception from this geometry.
To display successful delivery, observe a receiver event separately.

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
   transmission and inspect the frame in the signal details. An absent
   frame or a bit error produces no arc. One broadcast can produce
   several receiver events. This callback cannot establish the outcome
   of reassembly or address filtering.
3. Save the simulation time and endpoint positions under a key made
   from the service and the sending and receiving station IDs. A
   self-pair represents a ring. Further frames on a path replace its
   previous snapshot. No packet or transmission pointer is retained.
4. ``refreshDisplay()`` draws each active path and advances the highlight
   from the saved timestamp. The screen-space legend stays fixed as
   the user orbits. ``persistence`` controls removal. Use
   ``showcases/maritime-osg-vdes/check.py`` to compare each view with
   the observer-free control, then inspect the geometry in Qtenv.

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
