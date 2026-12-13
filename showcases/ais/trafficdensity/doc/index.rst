AIS Traffic Density
===================

How many ships can a shore receiver follow at once? The Automatic
Identification System (AIS) divides radio time into slots. A ship
chooses when to transmit using what it hears locally. Two distant
ships may each hear an empty slot and both be audible at the coast.
This makes the receiver's location as important as the fleet size.

Start with a compact fleet and vary the number and mix of vessels.
LowLoad and HighLoad place a Class B SO station among Class A vessels.
HighLoad run 0 uses 500 Class A vessels and run 1 uses 750.
MixedFleet includes both Class B access profiles.
RegionalScalability distributes the vessels among four clusters and records
RF transmission counts without the detailed observer.

Run the commands below from ``showcases/ais/trafficdensity``. Pass each
Cmdenv run's observation CSV to ``analyze-traffic-density.py``. The
analysis uses a one-second outcome drain and reports receiver-specific
delivery and arrival occupancy by frequency.
Unthresholded occupancy includes arrivals below the receiving radio's
detection threshold. Use the Class B SO MAC's previous-frame observations
when examining local congestion.

What makes a channel busy?
--------------------------

Count time at one receiver on one frequency. Imagine two 20 ms bursts
whose arrivals overlap for 5 ms in a 100 ms window. The transmitters
offer 40 ms of airtime between them. The receiver sees at least one
burst for 20 + 20 − 5 = 35 ms, or 35% occupancy. During 5 ms it sees
both. Counting bursts alone cannot recover either of those durations.

The distinction matters when separating fleets. A distant burst may
still reach the shore model at a very low level. Counting every
arrival describes activity across the modeled environment. Applying
a power threshold asks how much of that activity is appreciable at
a particular receiver. Neither measure alone tells us which packets
were decoded.

**Connect load to tracking.** Imagine ten missing reports from one
vessel, then spread the same ten losses across ten vessels. The total
delivery fraction is unchanged. The longest interval without an
update can be very different. Look at the age and coverage columns
alongside the channel statistics to expose that difference.

From local slot choices to a fleet measurement
----------------------------------------------

The Automatic Identification System (AIS) divides channel time
into slots. Each station has to decide which opportunities it can
use from its own observations. Even if all ships run the same
algorithm, two ships need not have decoded the same reservations.
The view from the shore antenna is another observation point.
Local congestion at a ship and overlap measured at shore can
therefore move in different directions.

The compact layout places ships on a grid with 25 columns. Each
step is 50 m east or south. The shore receiver is at (250, 250) m.
Class A stations travel at 5 m/s and the other profile at 8 m/s.
The low-load run adds one self-organizing Class B station to a
fleet of 100 Class A vessels. To inspect its choice in Qtenv,
expand ``ship[100].mac`` and compare the following vectors.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 30-39

Start with the evaluated frame and frequency, then inspect the
candidate count and the selected frequency. The two occupancy
vectors describe the station's observed channels. A rise in occupied
slots can leave fewer attractive choices. A selected opportunity
can still overlap another burst at shore. To test that last claim
you need the arrival records for the receiver in question.

Keep the population comparable
-------------------------------

Increasing the fleet changes both the offered load and the set of
ships whose deliveries enter a fleet average. Suppose every new
ship is farther from the receiver. The average may fall even if
the original ships continue to perform as before. Restricting the
comparison to the original 100 Class A vessels asks a cleaner
question about the effect of their new neighbors.

The separated case keeps those 100 vessels in place and moves
the added group 30 km. The map compresses this displacement for
display. Measure range from the coordinates in the model. At this
scale the computer can record a burst at the receiver even when
its contribution to interference is small. This is why the analysis
keeps physical arrival, overlapping arrival, decoding and delivery
as distinct stages.

For each matched seed, subtract the compact result from the
separated result before summarizing across seeds. Thousands of
packets in one run share the same evolving slot choices. Treating
each as a fresh experiment would overstate the precision of the
comparison.

Load and shore tracking
-----------------------

``CompareLowLoad`` and ``CompareHighLoad`` place 101 and 501 vessels in the
compact layout. Both sample every vessel at the shore tracker. They use
the same five seed sets and stop at 240 simulated seconds. The analysis
uses the interval from 60 s through 239 s, with the final second reserved
for receptions to finish. Each 501-vessel run can take several minutes
in a release build.

.. code-block:: sh

   inet -u Cmdenv -c CompareLowLoad -r 0
   inet -u Cmdenv -c CompareHighLoad -r 0
   python3 analyze-traffic-density.py results/CompareLowLoad-0.csv
   python3 analyze-traffic-density.py results/CompareHighLoad-0.csv

Compare the shore's position-report delivery, recorded awareness and
true-information freshness. The default freshness threshold is 30 s. The
age coverage shows how much eligible vessel-time had a defined age of
information. Run numbers 1 through 4 give the other matched seed sets.

Across the five seed sets, mean shore delivery fell from 54.8% to 8.9%.
Mean age for vessel-time with a defined age rose from 11.7 s to 33.4 s.
True-information freshness fell from 79.5% to 17.5% of eligible vessel-time.

.. figure:: media/load-and-freshness.png
   :alt: Paired seed results for shore delivery, age, freshness, and tracker awareness

   Shore results for the 101- and 501-vessel compact configurations. Each
   colored line pairs runs with the same seed set.

Fleet separation and shore reception
------------------------------------

``CompareSeparatedHighLoad`` moves the 401 added vessels by 30 km in the
positive scene Y direction. The shore position and the original 100
Class A trajectories match ``CompareHighLoad``. Both cases use the same
transmit powers, reception thresholds and fleet size.

.. code-block:: sh

   inet -u Cmdenv -c CompareSeparatedHighLoad -r 0
   python3 analyze-traffic-density.py results/CompareHighLoad-0.csv --first-class-a-vessels 100 --overlap
   python3 analyze-traffic-density.py results/CompareSeparatedHighLoad-0.csv --first-class-a-vessels 100 --overlap

Read the shore rows for the common 100 vessels. The overlap count uses
cached RF arrival intervals on the same physical frequency. The count
includes overlaps with weak bursts, so it describes timing. Comparing
delivery among overlapping reports shows how separation affects reception
in this scenario.

Across the five matched seed sets, separation raised mean delivery from
9.3% to 50.4% for the common vessels. Among their overlapping reports,
mean delivery rose from 1.3% to 46.3%.

.. figure:: media/fleet-topologies.png
   :alt: Initial vessel and shore positions for the three configurations

   The separated case uses a longer scene Y axis to show both groups.
   The shore station and the common 100 vessels retain their positions.

.. figure:: media/geometry-delivery.png
   :alt: Paired shore delivery results for all reports and overlapping reports

   Delivery for the common 100 Class A vessels across five matched seeds.

.. figure:: media/shore-packet-flow.png
   :alt: Radio transmissions branch into failed PHY receptions and decoded position reports

   Seed-0 report counts through the shore receiver in the two 501-vessel
   configurations. All reports in these two runs had a cached shore
   arrival and a completed PHY record.

View the configurations in Qtenv
--------------------------------

Select the canvas view for the same simulation by overriding the network
type. The separated case compresses the scene Y axis to fit both groups
on screen. Use Ctrl+L in the canvas to hide module names. Disable next-event
markers in Qtenv preferences so the small vessel symbols remain legible.
In the separated view, several rows project onto the same pixels.
Use the position plot above to count stations.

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

   The 101-vessel grid and shore station in Qtenv at initialization.

.. figure:: figures/qtenv-compact-high-load.webp
   :alt: Qtenv canvas of the compact 501-vessel configuration

   The 501-vessel compact configuration in Qtenv at initialization.

.. figure:: figures/qtenv-separated-high-load.webp
   :alt: Qtenv canvas of the 501-vessel configuration with two groups

   The separated 501-vessel configuration in Qtenv at initialization.
   The fleet groups are visible on the compressed Y axis.

Use ``python3 plot-comparisons.py doc/media`` to regenerate the performance
plots and diagrams from ``comparison-results.csv`` and the documented
initial geometry. The CSV records reductions of the load and separation
experiments for seed sets 0 through 4 and the same 60–239 s measurement
window as the commands above. The plotter requires Matplotlib 3.7 or later.

Longer research runs
--------------------

LowLoadResearch and HighLoadResearch sample the whole configured fleet at
the shore tracker and provide five seed sets per population. Pass
``--warmup 600 --drain 1`` to analyze
the 1,800-second measurement window. The CSV retains pre-window deliveries
for age calculations. These longer runs are intended for independent
replications after checking the warm-up interval and runtime budget.

Download the simulation configuration.
:download:`omnetpp.ini <../omnetpp.ini>`
