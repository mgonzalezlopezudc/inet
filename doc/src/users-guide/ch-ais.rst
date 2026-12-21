Maritime AIS
============

The Automatic Identification System (AIS) is the global maritime VHF broadcast
system used by ships and coastal Vessel Traffic Services (VTS) to exchange
position, course, speed, identity, and safety-related messages. INET's AIS
model implements a practical subset of ITU-R M.1371-6 link framing, TDMA
channel access, and payload encoding over a packet-level scalar radio medium,
enabling harbor-scale and coastal-scale studies of channel congestion,
interference, vessel tracking accuracy, NMEA 0183 integration, and closed-loop
co-simulation.

How AIS organizes time and channels
-----------------------------------

Before running a harbor scenario, it helps to understand how AIS shares the
maritime VHF spectrum without a central base station. Standard terrestrial AIS
operates on two dedicated 25 kHz VHF channels—**AIS 1** (161.975 MHz) and
**AIS 2** (162.025 MHz)—using Gaussian Minimum Shift Keying (GMSK) at
:math:`9{,}600\text{ bit/s}`. Rather than relying purely on random contention,
AIS divides every UTC minute on each channel into exactly **2,250 time slots**:

.. math::

   T_{\text{slot}} = \frac{60\text{ s}}{2{,}250} \approx 26.667\text{ ms}

At :math:`9{,}600\text{ bit/s}`, each slot carries 256 bits (including ramp-up,
training sequence, HDLC flags, payload, CRC, and guard buffer), which is
sufficient for a standard single-slot position report. Multi-slot binary
messages occupy up to three contiguous slots from a ship or up to five
contiguous slots from a shore base station. Crucially, because a multi-slot
burst must be **contiguous**, a vessel needing two adjacent slots cannot piece
together two isolated free gaps.

To coordinate access across dozens or hundreds of moving vessels, ITU-R M.1371
defines four complementary TDMA access schemes (plus a simpler carrier-sense
mode for small Class B craft):

* **SOTDMA (Self-Organizing TDMA):** Used by Class A transponders and Class B
  SO vessels for periodic position reports. Every station listens for a full
  60-second initialization minute to build a local map of occupied slots, then
  selects free slots and embeds reservation pointers inside its own position
  reports so neighboring stations avoid those slots in upcoming frames.
* **RATDMA (Random Access TDMA):** Used when a station sends its very first
  transmission or a spontaneous unscheduled message (such as a binary
  broadcast of up to three slots). The station picks randomly from candidate
  slots that appear free in its local map.
* **ITDMA (Incremental TDMA):** Allows a mobile station to announce an upcoming
  transmission (for instance, a binary broadcast) by placing a relative slot
  offset inside a scheduled position report. Listening stations mark the
  announced future slot busy before the data burst arrives.
* **FATDMA (Fixed Access TDMA):** Used by shore base stations to advertise
  repeating reserved slot blocks (via Message 20), protecting shore schedules
  and up to five-slot broadcasts from mobile contention.

.. figure:: maritime/ais-tdma-slots.svg
   :width: 100%
   :alt: Diagram of the 2,250-slot AIS minute frame comparing SOTDMA, RATDMA, ITDMA, and FATDMA access schemes.

   Anatomy of an AIS UTC minute and the four TDMA access schemes. Each station
   maintains its own *local* slot map based on frames it actually decoded; a
   missed announcement means two stations can disagree on whether a future slot
   is free.

Because every ship builds its slot map from the transmissions it personally
decodes, hidden terminals and packet loss can cause two vessels—or a vessel
and a shore station—to hold slightly different pictures of channel occupancy.
Always count transmissions at the source and successful decodes at a specific
receiver separately.

Set up a harbor
---------------

To run AIS simulations, enable ``Ais`` for the station models, ``AisExamples``
for the ready-made harbor networks, and ``AisShowcases`` for the comparative
measurement studies. A great starting point is ``MixedFleet`` in
``examples/ais``:

.. code-block:: sh

   cd examples/ais
   inet --release -u Qtenv -c MixedFleet -r 0

Let the simulation run past **60 s**. During the first minute, the vessels
silently listen to populate their local SOTDMA slot maps; you will see shore
station traffic during that interval even though no ship has transmitted its
own position report yet.

Every transmitting station carries two distinct identifiers: its **Maritime
Mobile Service Identity (MMSI)** (the 9-digit maritime radio identifier carried
inside AIS payloads) and its OMNeT++ **module index** (such as ``ship[0]``).
Record both when comparing runs that vary fleet size so that individual ships
remain unambiguously traceable.

INET provides three core NED building blocks for assembling an AIS network:

* :ned:`AisVessel` models a shipboard transponder. Its profile parameter
  selects **Class A** (``classA``), **Class B self-organizing TDMA**
  (``classBSo``), or **Class B carrier-sense TDMA** (``classBCs``, which
  listens briefly before transmitting in free slots without reserving future
  ones). Give each vessel a unique MMSI and a mobility module.
* :ned:`AisShoreStation` models a coastal shore station capable of emitting UTC
  time reports, shore commands, and FATDMA slot reservations.
* :ned:`AisRadioMedium` connects all stations over a shared VHF medium
  anchored to a geographic coordinate system so latitude, longitude, course,
  and antenna heights map accurately to radio geometry.

.. figure:: maritime/ais.webp
   :width: 85%
   :alt: The LowLoad Qtenv canvas shows 101 vessels around the shore station.

   The ``LowLoad`` topology in ``showcases/ais/trafficdensity`` places one
   Class B self-organizing vessel among 100 Class A ships around a shore
   station. Because channel occupancy is local to each receiver, a slot that
   looks idle to one vessel can already be busy at shore.

Schedule reports, shore commands, and binary broadcasts
-------------------------------------------------------

Beyond periodic position reports, the ``examples/ais`` configurations exercise
shore-to-ship commands and application-layer binary broadcasts (AIS Message 8).

A **shore command** is specified in XML with a simulation timestamp, channel
selector, and an ITU-R M.1371 Annex 7 hexadecimal payload that the base
station wraps in AIS link framing. When addressing a single vessel, the shore
station automatically transmits on the channel (AIS 1 or AIS 2) where it most
recently heard that target. For a dual-target command, shore uses that heard
channel whenever both targets agree or only one has been heard; otherwise—and
for all broadcasts or unheard vessels—it falls back to the configured channel.

Applications hosted on direct-UTC Class A, Class B SO, and shore stations can
send **Message 8 binary broadcasts** through an ``AisSocket``:

* By default, mobile stations use **RATDMA** (supporting up to three contiguous
  slots).
* Setting the MAC parameter ``preferReservedBroadcastAccess = true`` (which
  defaults to ``false``) allows a mobile station to announce an **ITDMA**
  burst inside a suitable scheduled position report, or allows a shore station
  to transmit inside a previously advertised **FATDMA** block (supporting up
  to five contiguous slots).
* Class B carrier-sense vessels do not deliver binary broadcasts to upper
  layers by default, but can opt into single-slot application delivery by
  setting ``mac.receiveBinaryBroadcasts = true``.

To attach a binary broadcast producer to an existing station, set
``hasApp = true``, choose ``AisBinaryBroadcastApp`` for ``app.typename``, and
configure a ``sendTime`` after the 60 s network-entry interval along with an
``applicationData`` payload string. In ``examples/ais``:

* Run ``BinaryBroadcast`` to observe three source requests at 132 s, 137 s,
  and 146 s.
* Run ``BinaryBroadcastRatdma`` for a 40-byte random-access burst from a ship,
  ``BinaryBroadcastFatdma`` for a 100-byte shore reservation burst, and
  ``BinaryBroadcastItdma`` for an ITDMA announcement embedded in a position
  report.

In ``BinaryBroadcastItdma``, the position report announces an increment of 28
slots. Multiplying by the slot duration gives
:math:`28 \times 60 / 2{,}250 \approx 0.747\text{ s}`, so the data burst
follows roughly 0.747 s after the announcement. Remember that a local success
status at the sender only confirms handoff to the radio—check for
``Received Message 8`` in the receiving application's log to verify over-the-air
delivery.

Choose a receiver model and interpret a vessel track
----------------------------------------------------

Each AIS receive channel has its own scalar listening band. The simulator
models RF timing, co-channel interference, and signal power at the **packet
level**, abstracting away raw GMSK baseband waveforms, antenna desensitization,
and adjacent-channel leakage.

Two packet-level reception models are available:

1. **Threshold reception (default):** Decides frame success deterministically
   from received signal power and SNIR thresholds.
2. **Calibrated packet-level GMSK error model:** Evaluates packet survival
   probabilistically from the SNIR profile across the frame, distinguishing
   early interference during the training/synchronization sequence from late
   interference in the payload.

To compare the two receivers side by side, run ``WeakLink`` in
``showcases/ais/phy``: run 0 configures the monitor radio with
``receptionModel = "threshold"``, whereas run 1 selects ``"gmsk"``. Under the
supplied weak-link geometry, the GMSK model decodes 41 of 48 reports. Use
``TrainingOverlap`` and ``LateOverlap`` in the same showcase to see how the
timing of an interfering burst within a 26.67 ms slot changes decoding
survival. Even with ``gmsk`` enabled, the model remains packet-level and does
not generate baseband waveform samples.

.. figure:: maritime/ais-tracking-extrapolation.svg
   :width: 100%
   :alt: True ship curved trajectory compared with discrete decoded AIS reports, constant-velocity extrapolation, and tracking error during an outage.

   How a shore tracker reconstructs vessel motion from discrete AIS snapshots.
   Between decoded reports, constant-velocity extrapolation projects the last
   valid position along its reported speed and course; if the ship turns during
   an outage or collision gap, tracking error grows until a fresh valid report
   arrives.

Setting ``enableTracker = true`` on a station activates an onboard **vessel
tracker** that retains the most recent decoded AIS observation for each remote
MMSI. Importantly, the tracker ages valid positions independently of newer
reports whose position fields are marked unavailable—so an empty position fix
never overwrites a good one. Setting ``predictionMode = "constantVelocity"``
extrapolates each retained track forward along its reported speed over ground
(SOG) and course over ground (COG) up to the configured prediction horizon:

.. math::

   \hat{\mathbf{p}}(t) = \mathbf{p}(t_0) + \mathbf{v}(t_0)\,(t - t_0)

The ``TrackedOpposingTraffic`` showcase visualizes both the shore station's
observed positions and its constant-velocity predictions.

If a ship's VHF mast is offset from its navigation reference point (or mounted
at a specific height above sea level), configure the radio port's
``mobilityModule`` to point to the antenna module's mobility provider. All
three radio chains then inherit the mast geometry for propagation calculations,
while the transponder continues encoding vessel position and motion from its
navigation mobility module.

For realistic over-water radio propagation, the maritime showcases also support
lossy coherent two-ray reflection over a flat Cartesian sea surface and smooth
spherical-Earth diffraction over WGS84 ECEF geometry, alongside optional
observation CSV exports for received power, physical arrival occupancy, report
delivery, and information freshness.

Measure what a station actually knows
-------------------------------------

To record receiver-local observations cleanly without intrusive logging, place
an :ned:`AisMeasurementObserver` module beside the stations in your network.
Its ``sources`` and ``receivers`` expressions match sibling module names:

* Set ``receivers = "shore"`` to restrict recording to a single coastal
  observation point.
* Set ``recordArrivals = true`` to capture *physical* RF arrivals in addition
  to decoded reports.
* Set a positive ``trackerSampleInterval`` to periodically sample the shore
  tracker's estimated positions and ages.

Comparing physical arrivals against decoded reports immediately reveals why a
track went stale: a signal may have physically reached the antenna only to
collide with another ship's burst or fall below receiver sensitivity. Only
decoded reports carrying valid coordinates can refresh a vessel's track.

For an interactive comparison between ground-truth ship motion and the last
usable shore report, see :ref:`ug:sec:visualization:maritime`. For antenna
height and coordinate conventions, see :ref:`ug:sec:medium:path-loss-models`.

Import real tracks and export NMEA 0183 reports
-----------------------------------------------

INET's AIS workflow connects smoothly to external maritime datasets and chart
viewers:

* **Track import:** Use the track preparation utilities in
  ``examples/mobility/maritime/scripts`` together with the imported-fleet
  generator in ``examples/ais`` to replay timestamped ship trajectories. The
  capture importer accepts validated single-sentence position reports from a
  timestamped NMEA file. Keep the generated track bundle intact alongside the
  simulation and consult its scenario manifest to select the proper analysis
  window.
* **NMEA 0183 export:** Run ``inet --debug -u Cmdenv -c NmeaHarbor`` in
  ``examples/ais`` to write ``shore.nmea``. The recorder formats decoded
  incoming reports as ``!AIVDM`` sentences and the station's own MAC
  submissions as ``!AIVDO`` sentences, automatically omitting unverified bands
  and channels outside AIS 1 and AIS 2. On Linux, enabling the optional
  ``AisNmeaLive`` feature adds a live loopback UDP streaming example in
  ``examples/aisnmea``.
* **Dataset export and validation:** The analysis exporter in
  ``showcases/ais/analysis`` writes receiver-local observation tables to
  separate CSV files. Reference payload test vectors, external receiver
  comparisons, and offline calibration replays live under
  ``tests/protocol/ais``.

Connect a live chart or closed-loop controller
----------------------------------------------

Two optional Linux features let external software interact with a running AIS
simulation:

**Read-only live chart feed (``AisNmeaLive``).** Start a local UDP listener on
port ``40001`` before launching ``LoopbackNmea`` in ``examples/aisnmea``, then
compare the streamed sentences against the recorded ``nmea.txt`` file.
``LoopbackStop`` demonstrates stopping the UDP stream before file recording
completes, while ``LoopbackLoss`` degrades reception so no reports decode,
leaving both outputs empty. Note that a multi-slot binary message spans
multiple NMEA sentences even though it represents a single decoded broadcast.

**Closed-loop co-simulation (``AisCoSimulation``).** When an external vessel
controller or autopilot needs to *react* to decoded AIS reports, use
``examples/aiscosimulation/run_cosimulation.py`` with the
``ClosedLoopOperational`` scenario. The controller and OMNeT++ advance across
fixed simulation-time barriers: the controller supplies vessel motion commands
between barriers and receives decoded AIS observations in return, allowing a
radio reception to trigger a subsequent evasive turn. Because timing is
deterministic, you can record a live session and replay it bit-for-bit to
verify that a maneuver was genuinely caused by a radio event.

From ``examples/aiscosimulation`` with a Linux debug build containing
``AisCoSimulation``, run the reference controller in record and replay modes
using fresh output directories:

.. code-block:: sh

   python3 run_cosimulation.py --config ClosedLoopOperational --seed 0 \
       --output-dir record-output --record session.jsonl
   python3 run_cosimulation.py --config ClosedLoopOperational --seed 0 \
       --output-dir replay-output --replay session.jsonl
   python3 run_cosimulation.py --compare record-output replay-output

Explore the :docs:`AIS showcases <showcases/ais/index.html>` for interactive
chart views, slot occupancy maps, physical-layer overlap traces, and a full
record-and-replay walkthrough.

.. tip:: Key Mental Model — Slot Ownership vs. Coastal Visibility

   A vessel transmitting in an uncontested SOTDMA slot guarantees only that its
   *local* frame left the antenna—not that a distant coast station decoded it
   without hidden-terminal overlap or updated its extrapolated track display.
   Always compare MAC slot logs against shore-side decoded report counts and
   track-age scalars.
