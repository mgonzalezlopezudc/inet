Maritime Networks
=================

Follow a position report from ship to shore, a range request from an autonomous
underwater vehicle (AUV) to an anchor, or a temperature observation from the seabed to a buoy.
Each demonstration shows how a packet exchange changes what happens next.
For a first simulation, start with the :doc:`seabed-to-shore tutorial </tutorials/maritime/doc/index>`.
To run a fleet without a GUI, try :ref:`lost bids in Cmdenv <maritime-fleet-cmdenv>`.
For a measured comparison, :doc:`test four survey decisions </tutorials/maritime/doc/autonomous-survey>`
against their controls.

.. figure:: sea.svg
   :width: 100%
   :alt: A vessel broadcasts its position to a coast station. An underwater network sends data to a buoy with wired, terrestrial and satellite routes to shore.

   Two archetypal journeys through the INET maritime showcases. Follow the
   dashed blue path for surface vessel reporting (AIS and VDES), or begin at
   the seabed sensor and follow the green acoustic hops upward to a surface
   gateway with wired, terrestrial, and satellite paths to shore.

Watch a packet exchange
-----------------------

.. toctree::
   :maxdepth: 1

   radio
   navigation
   fleet
   energy
   observatory

For an offline presentation, open ``showcases/maritime/demo.html`` in
a local checkout. The three clips cover the shared radio, fleet bids
and charging. Each includes a question and a comparison with another run.

To reproduce the comparisons, enable ``VdesExamples`` and
``CooperativeUnderwaterNetworking`` with their dependencies, build in
release mode and load the OMNeT++ and INET environments. From the INET
root, run the :download:`demonstration script <run_demo.py>` with
Python assertions enabled.

.. code-block:: bash

   python3 showcases/maritime/run_demo.py

The script runs six simulations and prints the results directory.
Compare AIS transmissions with successful data requests, then check
fleet commitments at 3 and 18 s and the battery balance at 40 s.

Choose an experiment
--------------------

.. list-table::
   :header-rows: 1
   :widths: 32 34 34

   * - Question
     - Change
     - Measure
   * - :doc:`Who gets airtime? <../vdes/integrated/doc/index>`
     - Satellite and coastal traffic
     - Access and completion times
   * - :doc:`When is a fix useful? <../underwaterranging/doc/fusion>`
     - Motion, depth and ranges
     - 3D position error
   * - :doc:`Can we range less often? <../underwaterranging/doc/adaptive-ranging>`
     - Acquisition interval
     - Requests and accuracy
   * - :doc:`Which anchor next? <../underwaterranging/doc/anchor-selection>`
     - Geometry and outages
     - Failed requests and error
   * - :doc:`Has the AUV arrived? <../underwaterranging/doc/waypoint-navigation>`
     - Uncertainty margin
     - Misses and mission time
   * - :doc:`Can the fleet agree? <../maritimecooperation/doc/fleet-autonomy>`
     - Bid loss or leader failure
     - Assignments and recovery
   * - :doc:`Is a charging stop needed? <../maritimecooperation/doc/energy-shared-dock>`
     - Battery and berth priority
     - Return time and queue waits
   * - :doc:`Where does a report wait? <../maritimegateway/doc/index>`
     - Shore connectivity
     - End-to-end delay and delivery

For the underlying models, see :doc:`Maritime networks </users-guide/ch-maritime>`
in the User’s Guide. Follow the surface path through :doc:`AIS </users-guide/ch-ais>`
and :doc:`VDES </users-guide/ch-vdes>`, or the underwater path through
:doc:`acoustic and optical links </users-guide/ch-acoustic>` and
:doc:`motion, access and routing </users-guide/ch-underwater>`.

Browse by topic
---------------

.. toctree::
   :maxdepth: 1

   AIS and vessel tracking <../ais/index>
   VHF data exchange <../vdes/index>
   Underwater physical layers <../underwater/index>
   Underwater networking <../underwater/networking>
   Cooperative underwater vehicles <../maritimecooperation/doc/index>
   JANUS signaling <../janus/index>
   Delay-tolerant networking <dtn>
   Maritime gateways and integration <gateways>
   End-to-end maritime capstone <../maritimecapstone/doc/index>
   AUV data-mule swarm, currents and SSP <../maritimeswarm/doc/index>

.. _maritime-study-setup:

From acoustic links to autonomous fleets
----------------------------------------

The following path connects propagation, position estimates and fleet decisions
using reproducible synthetic experiments. Build the release library with the
required features enabled and load the OMNeT++ and INET environments. Run the
commands from the INET root. Keep the output directories from each study.

1. Begin with the :doc:`seabed-to-shore tutorial </tutorials/maritime/doc/index>`.
   Step1 uses ``AcousticNetworking`` and sends three UDP datagrams across the
   acoustic channel. The complete tutorial regression also exercises the
   optical, energy, gateway, bundle and OSG configurations.
2. Follow :doc:`position fusion <../underwaterranging/doc/fusion>` through
   :doc:`waypoint navigation <../underwaterranging/doc/waypoint-navigation>`.
   Enable ``SyntheticAcousticRangingExchange`` and ``RuntimeRoutingShowcase``
   with their dependencies.
3. Enable ``CooperativeUnderwaterNetworking`` with its dependencies for
   :doc:`cooperative missions <../maritimecooperation/doc/index>`. Start with
   :doc:`two bidders <../maritimecooperation/doc/task-allocation>` and progress to
   :doc:`fleet recovery <../maritimecooperation/doc/fleet-autonomy>` or
   :doc:`adaptive charging <../maritimecooperation/doc/adaptive-reliable-dock>`.
   Several controllers use ideal local positions while remote reports cross
   the modeled acoustic channel.

Check the tutorial separately with
``python3 tests/maritime/maritime.py tutorial --mode release``.

.. _maritime-study-results:

Reproduce the navigation and cooperation studies
-------------------------------------------------

After :ref:`setting up the models <maritime-study-setup>`, open Bash at
the INET root. Use Python 3.11 or later with NumPy and assertions enabled.
Install Matplotlib to redraw the time series. Run this block once and
keep the shell open for the checker commands on the study pages.

.. code-block:: bash

   campaign=$(mktemp -d)
   echo "$campaign"
   python3 tests/maritime/maritime.py navigation cooperation --mode release \
       --jobs 4 --output "$campaign/results"

To run just one suite, keep only its name after ``maritime.py``.
``navigation`` runs four studies (171 simulations) and ``cooperation``
runs six (94 simulations). The task and avoidance pages share one study.
The runner invokes each checker automatically. Inspect
``$campaign/results/studies.json`` for the status and exact command,
then open the study's ``checker.log`` for the measurements. In a new
shell, set ``campaign`` to the printed directory to reuse these results.

The individual examples on the study pages are optional. Their result
directories lack the complete set of runs and the ``results.json``
manifest required by the study checkers. Keep the campaign directories
intact and run the checkers in the checkout that produced the results.

The runner guide at ``tests/maritime/README.md`` explains output files, dependency
requirements and saved-result comparison. Inspect the failed campaign's
``simulation.log`` for initialization or configuration errors, and its
``checker.log`` for a failed behavioral check. The studies quantify behavior
under stated model assumptions and synthetic sensor and channel inputs.

Live packet exchanges in Qtenv
------------------------------

Compare :doc:`one UDP delivery with five radio receptions <../visualizer/canvas/maritime/doc/index>`
on the underwater survey canvas. Switch to the surface chart to follow
Vega's broadcast to the two other ships and North Light. Both views use
the 2D canvas and can run without OpenSceneGraph.

Reading the 2D packet animations
--------------------------------

Start with :doc:`Slotted FAMA <../acousticfama/doc/index>` to follow a
request, clearance, data frame and acknowledgment. Then compare
:doc:`simultaneous JANUS transmissions <../janus/doc/contention>` or
:doc:`two satellite passes <../vdes/constellation/doc/index>`.

Read each sequence diagram from top to bottom. Each arrow follows a selected
transmission or local handoff from the simulation trace. A radio arrow shows
the signal path to one receiver. Decoding can still fail, as in the
:doc:`optical survey <../underwateroptical/doc/index>`.

* **Start** gives the departure time in simulation seconds. Compare these
  timestamps to measure gaps. Playback slows down short bursts and skips
  idle time.
* **Duration** is the time to transmit the frame. **Travel** is the time
  for its leading edge to reach the receiver. Add both to the start time
  to find when the last bit arrives. A dash marks a local handoff with
  no modeled link delay.

The captions identify the configuration and run. To replay a longer
recording, append the indicated time limit to the simulation command,
for example ``--sim-time-limit=304s`` for ``AmbientNoise``. The measurements
on each page use the original experiment settings.

3D maritime visualization
-------------------------

For an immediate three-dimensional visual introduction in Qtenv (requires
enabling the optional ``VisualizationOsg`` feature together with
``MaritimeOsgShowcase`` or ``MaritimeOsgVdesShowcase``), follow
:doc:`Nereid's dive <../maritime-osg-underwater/doc/index>` beneath the surface
and compare the arrival of the leading acoustic wavefront at the buoy with the
completion of the full report, or visit
:doc:`three ships at North Light <../maritime-osg-vdes/doc/index>` to contrast
an Application-Specific Message (ASM) broadcast with a shore-addressed VDE-TER
transfer on the same coastline:

.. toctree::
   :maxdepth: 1

   ../maritime-osg-underwater/doc/index
   ../maritime-osg-vdes/doc/index

Four guided learning paths
--------------------------

If you prefer to explore through a concrete engineering problem rather than by
protocol layer, follow one of these four curated paths:

**1. A vessel disappears from the shore display.** Start with
:doc:`a harbor maneuver <../ais/vesselmobility/doc/index>`, watching a ship
slow down and turn while inspecting the discrete AIS position reports decoded
ashore. Next, open :doc:`the outage experiment <../ais/vesseltracking/doc/index>`,
where the vessel resumes transmitting at ``240 s``, and diagnose why the shore
tracker still displays a gap. Zoom down to a single 26.67 ms burst in
:doc:`the AIS receiver study <../ais/phy/doc/index>` to separate physical radio
reception from a usable position update. Finally, close the loop in
:doc:`AIS co-simulation <../ais/cosimulation/doc/index>`, where an incoming
radio report steers a vessel's autopilot, and measure how soon the coast
station learns of the turn.

**2. A seabed battery must survive an entire survey.** Begin by
:doc:`accounting for a single acoustic report <../acousticenergy/doc/index>`,
separating idle listening from framing overhead. Next,
:doc:`let two sensors compete <../acousticfama/doc/index>` to see how a
Slotted FAMA reservation saves data frames from collision while spending
control-exchange energy of its own. Then compare communication energy against
:doc:`the vehicle's mechanical propulsion budget <../underwatermobility/doc/index>`,
keeping track of which subsystems each showcase meters before combining totals.

**3. A ship needs to send a hundred application bytes.** First locate free
slots inside :doc:`the AIS slot map <../ais/access/doc/index>` and measure
:doc:`how contiguous multi-slot bursts behave <../ais/multislot/doc/index>`.
Then :doc:`export the decoded message as NMEA 0183 sentences <../ais/nmea/doc/index>`
to see whether a four-slot radio transmission produces four separate sentences
at the chart plotter. Finally, compare crowding AIS against
:doc:`offloading application traffic onto VDES ASM <../vdes/asmoffloading/doc/index>`.

**4. A seabed measurement misses its freshness deadline.** Start by comparing
:doc:`two services that both achieve 100% delivery <../maritimegateway/freshness/doc/index>`
yet yield very different information ages. Trace
:doc:`sequence 1 across two relays and a scheduled link <../scheduledobservation/doc/index>`,
pinpointing the five seconds it spends waiting inside the buoy. Then
:doc:`give the gateway three competing surface bearers <../maritimegatewayvde/adaptive/doc/index>`
and observe how a newer observation overtakes an older one ashore. Finish with
:doc:`VDE-SAT satellite paging <../vdes/satellite/doc/index>` to understand why
a high-rate radio can still take tens of seconds to complete a request.

Reading and timing the simulations
----------------------------------

.. figure:: ../underwater/figures/maritime-icons.svg
   :width: 100%
   :alt: Symbols for sensor, relay, range anchor, survey vehicle, buoy, station, bridge, shore sink, vessel classes and satellite.

   Fixed-size Qtenv icon vocabulary used across the maritime showcases. Vessel
   bows point along their displayed heading whenever rotation is enabled; in
   schematic layouts, always read physical distances from the mobility model
   rather than measuring pixels on the canvas.

Run every command from the directory specified on each showcase page with both
the OMNeT++ and INET environments loaded and the required project features
built (matching your release or debug library mode). Use
``inet -u Qtenv -c NAME -r 0`` to inspect a run interactively, or ``Cmdenv``
for batch data collection. Check each page's iteration table carefully: higher
run numbers can sweep scenario parameters rather than merely changing random
seeds.

Across all maritime studies, decompose every packet journey into three
measurable intervals—**waiting** (:math:`T_{\text{wait}}`), **transmission**
(:math:`T_{\text{tx}}`), and **propagation** (:math:`T_{\text{prop}}`):

.. math::

   T_{\text{total}} = T_{\text{wait}} + T_{\text{tx}} + T_{\text{prop}}

For instance, a :math:`1.0\text{ s}` acoustic frame that waits :math:`2.0\text{ s}`
before crossing a :math:`150\text{ m}` link at :math:`1{,}500\text{ m/s}`
(:math:`T_{\text{prop}} = 0.1\text{ s}`) finishes arriving at :math:`3.1\text{ s}`.
Doubling the modem bit rate saves at most :math:`0.5\text{ s}`; eliminating the
access wait saves four times as much. Each showcase asks which of those clocks
you can actually control—and what it costs to shrink it.
