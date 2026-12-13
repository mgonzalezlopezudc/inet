Maritime Networks
=================

A ship turns in a harbor. When does its new heading appear on a
shore display? A sensor on the seabed records a change. How long
before someone on land can read it? Both questions involve a radio
link, but the largest delay may occur before the first bit goes on
the air.

.. figure:: sea.svg
   :width: 100%
   :alt: A vessel broadcasts its position to a coast station. An underwater network sends data to a buoy with wired, terrestrial and satellite routes to shore.

   Two journeys through the maritime models. Follow the dashed blue
   line for vessel reports or start at the sensor and follow the
   green hops up to the gateway. The drawing brings together links
   studied in different simulations.

.. toctree::
   :maxdepth: 1

   AIS and vessel tracking <../ais/index>
   VHF data exchange <../vdes/index>
   Underwater physical layers <../underwater/index>
   Underwater networking <../underwater/networking>
   JANUS signaling <../janus/index>
   Delay-tolerant networking <dtn>
   Maritime gateways and integration <gateways>

To see the underwater link in three dimensions, follow
:doc:`Nereid's dive <../maritime-osg-underwater/doc/index>` in Qtenv and compare
the first wavefront at the buoy with the arrival of the complete report.
Above the surface, follow :doc:`three ships at North Light
<../maritime-osg-vdes/doc/index>` and compare an ASM broadcast with
an addressed transfer from shore.

Four guided experiments
-----------------------

**A vessel disappears from the display.** Start with
:doc:`a harbor maneuver <../ais/vesselmobility/doc/index>`.
Watch a ship stop and turn, then inspect the position reports received
at shore. In :doc:`the outage experiment <../ais/vesseltracking/doc/index>`
the vessel restarts at 240 s. Why does the tracker still show a gap?
Follow a single burst through :doc:`the AIS receiver <../ais/phy/doc/index>`
to distinguish radio reception from a usable position update.
Finally, :doc:`let an incoming report steer a vessel <../ais/cosimulation/doc/index>`
and time how soon the coast station hears about the turn.

**A battery has to last through a survey.** First
:doc:`account for a single acoustic report <../acousticenergy/doc/index>`.
Then :doc:`let two sensors compete <../acousticfama/doc/index>`.
A reservation can save a data frame while consuming energy of its own.
Compare this with :doc:`the vehicle's propulsion budget <../underwatermobility/doc/index>`.
Keep track of which devices each study meters before adding anything up.

**A vessel has a hundred bytes to send.** Find room in
:doc:`the AIS slot map <../ais/access/doc/index>` and measure
:doc:`how long the burst lasts <../ais/multislot/doc/index>`.
Then :doc:`export the decoded message <../ais/nmea/doc/index>`.
Does a four-slot transmission produce four sentences on the chart
application's input? Compare that result with
:doc:`moving application traffic to another channel <../vdes/asmoffloading/doc/index>`.

**A measurement misses its deadline.** Compare
:doc:`two services with perfect delivery <../maritimegateway/freshness/doc/index>`.
Then follow
:doc:`sequence 1 through two relays <../scheduledobservation/doc/index>`.
Try to locate the five seconds spent waiting at the buoy. Then
:doc:`give the gateway three ways to reach shore <../maritimegatewayvde/adaptive/doc/index>`.
Find the first observation sent and the first one delivered. Use
:doc:`satellite paging <../vdes/satellite/doc/index>` to explain
why a fast radio can still take tens of seconds to complete a request.

Reading the simulations
-----------------------

.. figure:: ../underwater/figures/maritime-icons.svg
   :width: 100%
   :alt: Symbols for sensor, relay, range anchor, survey vehicle, buoy, station, bridge, shore sink, vessel classes and satellite.

   Qtenv uses fixed-size symbols. Vessel bows point along the displayed
   orientation when rotation is enabled. In a schematic view, read
   coordinates from the mobility model to measure distance.

Run commands from the directory named on each page with the OMNeT++
and INET environments loaded and the relevant project features built.
Use ``inet -u Qtenv -c NAME -r 0`` to inspect a named configuration or
select ``Cmdenv`` for a batch run. Use the same build mode as the
library. The pages distinguish seed repetitions from parameter sweeps.
Run numbers can select different scenarios even with the same seed.

For any packet, mark the instant it is ready, the first and last bits
sent, and the last bit received. The intervals measure waiting,
transmission and propagation respectively. A 1 s frame sent after
a 2 s wait on a 150 m link at 1,500 m/s finishes arriving at 3.1 s.
Doubling the bit rate saves at most 0.5 s. Removing the wait saves
four times as much. The rest of the tour asks which of those clocks
you can actually change.
