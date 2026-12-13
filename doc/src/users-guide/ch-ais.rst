Maritime AIS
============

The Automatic Identification System (AIS) model exchanges terrestrial vessel
reports and shore commands over VHF. The model implements a subset of ITU-R M.1371-6
payloads and link framing with a scalar radio medium.

Set up a harbor
---------------

Enable ``Ais`` for the station models, ``AisExamples`` for the harbor
networks and ``AisShowcases`` for the measurement studies. Start in
``examples/ais`` with ``inet --release -u Qtenv -c MixedFleet -r 0``. Run
past 60 s. The vessels spend their first minute listening. You can see shore
traffic during that interval even though no vessel has yet sent its own
position report.

A Maritime Mobile Service Identity (MMSI) identifies the transmitter across
the simulation. A module index identifies a particular instance in the
network. Record both when comparing runs that change fleet size.

Use :ned:`AisVessel` for a ship station. Its profile selects Class A
(classA), Class B self-organizing TDMA (classBSo) or Class B carrier
sense (classBCs). Each vessel needs a unique MMSI and a mobility module.
Use :ned:`AisBaseStation` for shore time reports and slot reservations.
Attach the stations to an :ned:`AisRadioMedium` and supply a geographic
coordinate system for their positions.

.. figure:: maritime/ais.webp
   :width: 85%
   :alt: The LowLoad Qtenv canvas shows 101 vessels around the shore station.

   In ``showcases/ais/trafficdensity``, ``LowLoad`` puts one Class B
   self-organizing vessel among 100 Class A vessels. Each station builds
   its own picture of channel use. A gap at one vessel can be busy at shore.

Schedule reports and application data
-------------------------------------

On each radio channel, a minute contains 2,250 slots. One slot lasts about
26.667 ms. A vessel that needs two adjacent slots cannot use two isolated
gaps. A station learning about reservations from received reports can miss
one when a report is lost. Count transmissions at the source and successful
decodes at a specified receiver separately.

The ``examples/ais`` configurations demonstrate the station profiles and shore
commands. A shore command's XML entry gives a simulation time, channel and
an Annex 7 payload in hexadecimal. The radio sends that payload using AIS
link framing. For an addressed command, shore uses the channel on which it
last heard the target. For two targets, shore uses that channel if the known
channels agree or only one target has been heard. The configured channel
applies to broadcasts, unheard targets and targets last heard on different
channels.

Applications on direct-UTC Class A, Class B SO and shore stations can send
Message 8 broadcasts through an ``AisSocket``. RATDMA supports
bursts of up to three slots. Setting the MAC's
``preferReservedBroadcastAccess`` parameter to true enables a mobile to
use a suitable scheduled position report to announce an ITDMA burst, or
a shore station to use a previously advertised FATDMA reservation.
Shore FATDMA supports up to five slots. The option defaults to false.

To add a producer to an existing station, set ``hasApp = true`` and
select ``AisBinaryBroadcastApp`` as ``app.typename``. Give the
application a ``sendTime`` after network entry and an ``applicationData``
string. For example, run ``BinaryBroadcast`` in ``examples/ais`` and
look for the three source requests at 132, 137 and 146 s. A Class B
carrier-sense receiver can opt into single-slot application delivery
with ``mac.receiveBinaryBroadcasts = true``.

Run ``BinaryBroadcastRatdma`` for a 40-byte request from a vessel,
``BinaryBroadcastFatdma`` for a 100-byte request from shore and
``BinaryBroadcastItdma`` for an announcement in a scheduled position report.
In the last case the announcement points 28 slots ahead. Look for the data
about 0.747 s later. The local success result confirms submission to the
radio. Check ``Received Message 8`` in the receiving application's log for
delivery.

Choose a receiver and interpret a track
---------------------------------------

Each receive channel has its own scalar listening band. The simulation
represents RF timing and interference at packet level. It abstracts the
GMSK waveform, antenna desensitization and adjacent-channel leakage.

The default threshold receiver makes a decision from signal conditions. To
compare it with a calibrated packet-level error model, run ``WeakLink`` in
``showcases/ais/phy``. Run 0 sets the monitor radio's ``receptionModel`` to
``threshold`` and run 1 selects ``gmsk``. In the supplied weak-link geometry,
the second run decodes 41 of 48 reports. Use ``TrainingOverlap`` and
``LateOverlap`` to change which part of the frame experiences interference.
The GMSK model still works with packets, so it cannot produce waveform
samples.

Set ``enableTracker`` to true on a station to retain the last AIS observations
decoded there. The tracker ages valid positions independently of newer
reports carrying unavailable positions. Set ``predictionMode`` to
``constantVelocity`` to extrapolate from the retained report's speed and course
within the configured horizon. The ``TrackedOpposingTraffic`` showcase displays
the shore station's observed and predicted positions.

To give a station separate antenna geometry, configure its radio port's
mobilityModule to reference the antenna mobility provider from the antenna
module. All three radio chains use that provider. The station continues to
encode motion and position from its navigation mobility.

The maritime showcases use optional observation CSV files for received
power, physical arrival occupancy, report delivery, and information freshness.
Their propagation alternatives include lossy coherent reflection over a
flat Cartesian surface and smooth spherical-Earth diffraction over WGS84
ECEF geometry.

Measure what a station knows
----------------------------

Place :ned:`AisMeasurementObserver` beside the stations. The ``sources``
and ``receivers`` expressions match sibling names. Set ``receivers``
to ``"shore"`` to restrict the observation point and ``recordArrivals``
to true to include physical arrivals. Set a positive
``trackerSampleInterval`` to sample a tracker. A physical arrival
can overlap another signal or fall below sensitivity. Only decoded
reports can refresh the track.

For an interactive comparison of motion and the last usable report,
see :ref:`ug:sec:visualization:maritime`. For antenna height and
coordinate conventions see :ref:`ug:sec:medium:path-loss-models`.

Import tracks and export reports
--------------------------------

Use the track preparation tool in ``examples/mobility/maritime/scripts``
and the imported-fleet generator in ``examples/ais`` to replay timestamped
vessel positions. The capture importer accepts validated single-sentence
position reports from a timestamped NMEA file. Preserve the generated track
bundle through the simulation and use its scenario manifest to select the
analysis window.

Run ``inet --debug -u Cmdenv -c NmeaHarbor`` in ``examples/ais`` to record
``shore.nmea``. The recorder emits VDM for reports decoded by the selected
station and VDO for its own MAC submissions. It omits unverified bands
and bands other than AIS 1 and AIS 2. On Linux, the optional
``AisNmeaLive`` feature adds a loopback UDP example in ``examples/aisnmea``.

The exporter in ``showcases/ais/analysis`` preserves the receiver-local
observation records as separate CSV tables. See ``tests/protocol/ais`` for
reference payload vectors, the external receiver comparison and the
offline calibration replay. The optional Linux ``AisCoSimulation``
feature connects a local controller to the examples in
``examples/aiscosimulation`` using fixed simulation-time barriers.

Connect a chart or a controller
-------------------------------

For a read-only chart feed, enable ``AisNmeaLive`` and start a local UDP
listener on port 40001 before running ``LoopbackNmea`` in
``examples/aisnmea``. Compare the received sentences with ``nmea.txt``.
``LoopbackStop`` ends the UDP feed before recording ends. ``LoopbackLoss``
prevents the receiver from decoding reports, leaving both outputs empty. A
multipart message needs several sentences even though it represents one
decoded broadcast.

For feedback into motion, use
``examples/aiscosimulation/run_cosimulation.py`` with the
``ClosedLoopOperational`` scenario. The controller supplies motion between
barriers and receives observations from the simulation. A decoded report can
affect a later motion segment. Compare the recorded and replayed trajectories
before attributing a turn to a radio event.

From ``examples/aiscosimulation`` with a Linux debug build containing
``AisCoSimulation``, choose fresh output names and run the reference
controller twice. The replay uses the recorded controller exchange.

.. code-block:: sh

   python3 run_cosimulation.py --config ClosedLoopOperational --seed 0 \
       --output-dir record-output --record session.jsonl
   python3 run_cosimulation.py --config ClosedLoopOperational --seed 0 \
       --output-dir replay-output --replay session.jsonl
   python3 run_cosimulation.py --compare record-output replay-output

See the :docs:`AIS experiments <showcases/ais/index.html>` for the chart,
slot maps, receiver traces and a complete record-and-replay exercise.
