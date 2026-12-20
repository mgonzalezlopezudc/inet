AIS Traffic Density
===================

How many vessels can a single shore station track reliably at once? Because
AIS stations select future TDMA slots based only on what they hear locally,
two distant ships can independently pick the same empty slot and collide at
a coastal receiver that hears them both. Channel capacity therefore depends as
much on spatial geometry and receiver placement as on total fleet size.

This showcase starts with a compact harbor fleet and scales both vessel count
and spatial layout. ``LowLoad`` and ``HighLoad`` place a Class B SO station
among Class A vessels (with ``HighLoad`` run 0 using 500 Class A vessels and
run 1 using 750). ``MixedFleet`` combines both Class B access profiles, while
``RegionalScalability`` distributes vessels across four clusters and records
RF transmission counts without the detailed observer.

Run the commands below from ``showcases/ais/trafficdensity`` and feed each
Cmdenv run's observation CSV to ``analyze-traffic-density.py``. The analyzer
applies a one-second outcome drain and reports receiver-specific delivery and
arrival occupancy per frequency—where unthresholded occupancy counts all
arrivals including those below the radio's detection threshold. To inspect
local channel congestion from a ship's own perspective, examine the Class B SO
MAC's previous-frame observation vectors.

.. video:: trafficdensity-packets.mp4
   :width: 100%
   :align: center

``LowLoadFingerprint``, run 0. Three ships transmit at the same instant on
161.975 MHz. Compare the arrival offsets at the shore receiver in this
excerpt from the fleet recorder.

What makes a channel busy?
--------------------------

Measure time at a single receiver on a single frequency. Suppose two 20 ms
bursts arrive within a 100 ms window and overlap by 5 ms. Together the
transmitters offer :math:`20 + 20 = 40\;\text{ms}` of airtime, yet the
receiver sees at least one active burst for only

.. math::

   20 + 20 - 5 = 35\;\text{ms} \quad (35\%\;\text{occupancy}),

with both bursts colliding during the 5 ms overlap. Simply counting bursts
cannot recover either the occupied duration or the collision window.

That distinction becomes critical when fleets are spatially separated. A very
distant burst may still register as a low-power arrival in the radio medium:
unthresholded occupancy captures total RF activity across the modeled region,
whereas thresholded occupancy measures how much of that activity is
appreciable at a given receiver. Neither occupancy metric alone tells you
which packets were actually decoded.

**Connect channel load to tracking quality.** Losing ten consecutive reports
from one ship produces the exact same aggregate delivery fraction as losing
one report from each of ten ships—yet the worst-case gap without a position
update is ten times longer. Reading age of information (AoI) and coverage
alongside channel statistics exposes that hidden disparity.

From local slot choices to a fleet measurement
----------------------------------------------

Under AIS's self-organized slot schedule, every station chooses transmission
opportunities from its own local frame map. Even when all vessels run the same
algorithm, range limits and collisions mean they do not decode identical sets
of reservations, and the shore antenna observes yet another vantage point. As
a result, local slot occupancy perceived by a ship and RF overlap measured at
shore can diverge substantially.

In the compact layout, ships are placed on a 25-column grid spaced 50 m apart
east and south, with the shore receiver at :math:`(250, 250)\;\text{m}`.
Class A vessels move at 5 m/s and the other profile moves at 8 m/s. The
low-load configuration adds one self-organizing Class B vessel to 100 Class A
vessels; to inspect how it selects slots in Qtenv, expand ``ship[100].mac``
and compare the vectors recorded below:

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 30-39

Start with the evaluated frame and frequency, then compare the candidate slot
count and selected frequency against the two channel-occupancy vectors. Higher
local occupancy narrows the pool of clean candidates, yet even a locally
uncontested slot can still collide with another burst at shore—which is why
confirming overlap requires the shore receiver's own arrival records.

Keep the population comparable
------------------------------

Adding more vessels changes two things simultaneously: it raises channel load,
and it alters the population over which fleet averages are computed. If newly
added vessels sit farther from shore, the fleet-wide average can drop even
when the original ships perform identically. Restricting the comparison to the
original 100 Class A vessels isolates the true interference impact of adding
neighbors.

In the separated scenario, those 100 Class A vessels keep their exact
positions and trajectories while the 401 added vessels are shifted 30 km away
(compressed visually on the map; always measure range from model coordinates).
At 30 km, the simulator still records weak RF arrivals at shore even when
their interference power is small—so the analysis explicitly separates
physical arrival, time overlap, PHY decoding, and application delivery.

Finally, because thousands of packets within a single run share the same
evolving SOTDMA slot reservations, treating each packet as an independent
sample would severely overstate statistical precision. Instead, pair each
compact run with its matched-seed separated run and take the per-seed
difference before summarizing across seeds.

Load and shore tracking
-----------------------

``CompareLowLoad`` (101 vessels) and ``CompareHighLoad`` (501 vessels) share
the compact layout, sample every vessel at the shore tracker, and run across
the same five seed sets for 240 simulated seconds. The analyzer evaluates the
60–239 s window, reserving the final second for in-flight receptions to finish
(each 501-vessel release run takes several minutes):

.. code-block:: sh

   inet -u Cmdenv -c CompareLowLoad -r 0
   inet -u Cmdenv -c CompareHighLoad -r 0
   python3 analyze-traffic-density.py results/CompareLowLoad-0.csv
   python3 analyze-traffic-density.py results/CompareHighLoad-0.csv

Compare shore position-report delivery, recorded tracker awareness, and
true-information freshness (default freshness threshold: 30 s), using age
coverage to see what fraction of eligible vessel-time had a defined age of
information. Run numbers 1 through 4 provide the remaining matched seed sets.

Across all five seed sets, scaling from 101 to 501 compact vessels drove mean
shore delivery down from 54.8% to 8.9%, pushed mean age (over vessel-time with
a defined age) from 11.7 s to 33.4 s, and cut true-information freshness from
79.5% to 17.5% of eligible vessel-time.

.. figure:: figures/load-and-freshness.png
   :alt: Paired seed results for shore delivery, age, freshness, and tracker awareness

   Shore tracking metrics for the 101- and 501-vessel compact configurations;
   each colored line connects runs sharing the same seed set.

Fleet separation and shore reception
------------------------------------

``CompareSeparatedHighLoad`` displaces the 401 added vessels by 30 km along
the positive scene Y axis while keeping the shore station, transmit powers,
reception thresholds, fleet size, and the original 100 Class A trajectories
identical to ``CompareHighLoad``:

.. code-block:: sh

   inet -u Cmdenv -c CompareSeparatedHighLoad -r 0
   python3 analyze-traffic-density.py results/CompareHighLoad-0.csv --first-class-a-vessels 100 --overlap
   python3 analyze-traffic-density.py results/CompareSeparatedHighLoad-0.csv --first-class-a-vessels 100 --overlap

Inspect the shore rows for the common 100 vessels. Here, the overlap count
uses cached RF arrival intervals on the same physical frequency—including
overlaps with weak distant bursts—so it captures pure arrival timing, while
delivery *among overlapping reports* reveals how spatial separation restores
capture and reception.

Across the five matched seed sets, moving the added group 30 km away lifted
mean delivery for the common 100 vessels from 9.3% to 50.4%, and boosted
delivery among their overlapping reports from 1.3% to 46.3%.

.. figure:: figures/fleet-topologies.png
   :alt: Initial vessel and shore positions for the three configurations

   Initial layouts for the three configurations; the separated case extends
   the scene Y axis to display both groups while keeping the shore station and
   the common 100 vessels fixed.

.. figure:: figures/geometry-delivery.png
   :alt: Paired shore delivery results for all reports and overlapping reports

   Paired-seed shore delivery for the common 100 Class A vessels across all
   reports and across overlapping reports.

.. figure:: figures/shore-packet-flow.png
   :alt: Radio transmissions branch into failed PHY receptions and decoded position reports

   Seed-0 packet flow through the shore receiver for both 501-vessel
   configurations; every report in these two runs produced a cached shore
   arrival and a completed PHY record.

View the configurations in Qtenv
--------------------------------

To inspect the same simulations graphically, override the network type to
``AisTrafficDensityView``. Because the separated layout compresses the scene Y
axis to fit both groups on screen, several vessel rows project onto the same
pixels—use the topology plot above for exact station counts. Press Ctrl+L to
hide module labels and disable next-event markers in Qtenv preferences so the
vessel symbols stay legible:

.. code-block:: sh

   inet -u Qtenv -c CompareLowLoad -r 0 \
     --network=inet.showcases.ais.trafficdensity.AisTrafficDensityView \
     '--*.sceneVisualizer.viewScale="0.62 0.7"'
   inet -u Qtenv -c CompareHighLoad -r 0 \
     --network=inet.showcases.ais.trafficdensity.AisTrafficDensityView \
     '--*.sceneVisualizer.viewScale="0.62 0.47"'
   inet -u Qtenv -c CompareSeparatedHighLoad -r 0 \
     --network=inet.showcases.ais.trafficdensity.AisTrafficDensityView \
     '--*.sceneVisualizer.viewScale="0.62 0.0157"'

.. figure:: figures/qtenv-low-load.webp
   :alt: Qtenv canvas of the compact 101-vessel configuration

   The 101-vessel compact grid and shore station in Qtenv at initialization.

.. figure:: figures/qtenv-compact-high-load.webp
   :alt: Qtenv canvas of the compact 501-vessel configuration

   The 501-vessel compact configuration in Qtenv at initialization.

.. figure:: figures/qtenv-separated-high-load.webp
   :alt: Qtenv canvas of the 501-vessel configuration with two groups

   The separated 501-vessel configuration in Qtenv at initialization, with both
   fleet groups visible along the compressed Y axis.

Run ``python3 plot-comparisons.py doc/figures`` (Matplotlib 3.7 or later) to
regenerate the performance charts and diagrams from ``comparison-results.csv``
and the documented initial geometry. That CSV summarizes seed sets 0 through 4
over the same 60–239 s measurement window used above.

Longer research runs
--------------------

``LowLoadResearch`` and ``HighLoadResearch`` sample the entire configured
fleet at the shore tracker across five seed sets per population. Pass
``--warmup 600 --drain 1`` to analyze the 1,800-second measurement window
(the CSV retains pre-window deliveries so initial ages are well defined). Use
these longer runs for independent replications once you have verified your
warm-up interval and runtime budget.

Download the simulation configuration:
:download:`omnetpp.ini <../omnetpp.ini>`
