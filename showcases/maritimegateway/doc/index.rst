Charted Underwater Monitoring
=============================

Two underwater sensors send timestamped observations to a buoy, which
queues and forwards them over Ethernet. The configurations isolate the
effects of acoustic contention, a closed shore service window, and
mobility along a prepared track.

.. figure:: media/qtenv-maritimegateway.png
   :align: center
   :width: 580px
   :alt: Survey track, fixed sensor and buoy with an Ethernet link to shore.

   ``ChartedMobility`` at initialization in Qtenv. The black line is
   the wired shore link. The orange line traces the survey route.

Keep a ledger at the buoy
-------------------------

The buoy joins two links with different service times. A hydrophone
may finish receiving a frame while the surface service is closed.
By storing the observation, the buoy allows the two links to work at
different times. The tradeoff is that a delivered measurement can be
old by the time anyone reads it.

For one identity, record generation, buoy receipt, gateway submission
and shore receipt. Subtract consecutive timestamps. The first interval
includes acoustic access and transmission as well as propagation.
The second measures waiting at the gateway. The third covers the
remaining trip. Adding the three reconstructs the age at shore.

**Check counts before averaging.** Starting with an empty queue, count
admitted observations. Subtract records removed for service and any
discarded from the queue. The remainder should match the backlog.
If nothing reached the buoy, opening the service window earlier cannot
recover those observations.

The paired means below differ by roughly 12 s. Check which interval
grew in the records file. In the contention run there are no delivered
records to average. Reporting zero delay would make complete loss
look like instant delivery.

Setting up the observatory
--------------------------

The diagram contains five hosts. Only ``survey`` and ``sensor``
generate measurements in the comparison. The vessel provides a
landmark on the chart. The buoy has an acoustic interface facing
the instruments and an Ethernet interface facing shore. An IP
configuration module assigns addresses on these two networks.

The instruments each send four temperature observations at five-second
intervals. The payload is the same at both sources. Identify a record
by its source number and sequence instead. Source 42 belongs to the
survey and 43 to the fixed instrument. Sequence zero from one source
and sequence zero from the other are independent measurements.

At the buoy, ``MarineObservationGateway`` terminates the incoming
UDP transfer. It checks the observation and admits it to a first-in,
first-out queue when space permits. A separate socket submits the
record on the shore subnet. This arrangement lets the gateway
control service independently of the original sender. An IP router
forwarding each datagram immediately could not reproduce a period
of intentional storage in this way.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 92-106

Reconstruct the first service window
-------------------------------------

In the direct run the first instrument starts at 2 s and its
neighbor at 4 s. The two paths have equal range. Propagation
therefore preserves the two-second separation. In the contention
case, the second instrument starts at 2.2 s. The same 0.2 s offset
recurs every five seconds. The first acoustic frame is still being
received when its competitor arrives. There is no independent
random phase on each new report to break this pattern.

The buffered run restores the original spacing but holds surface
service closed until 20 s. The last reports leave at 17 and 19 s.
With a trip to the buoy of just under a second, all eight records
can accumulate by opening time. The queue allows eight entries and
2,048 bytes. These limits apply simultaneously. The byte limit can
matter first with larger payloads.

At one submission per second the expected service starts are
20 through 27 s. Their mean is 23.5 s. The mean generation time
is 10.5 s. The difference predicts the 13 s mean at shore to the
precision shown below. This calculation explains the delay using
only the arrival order and service rule. Try reducing the queue
to four entries. Check admission losses before interpreting any
decrease in mean age among the surviving records.

Running the Showcase
--------------------

Enable ``MaritimeObservationGatewayShowcases`` and run from
``showcases/maritimegateway``.

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in DirectPathUdp ContendedAcoustic BufferedSurface ChartedMobility; do
       inet -u Cmdenv -c "$config" -r 0..4 --result-dir="$result_dir" || exit 1
   done
   python3 analyze_gateway.py "$result_dir" --plot "$result_dir/comparison.png" \
       --records "$result_dir/records.csv" > "$result_dir/metrics.csv"

Open ``ChartedMobility`` in Qtenv to see the static track overlay.
Run ``inet -u Cmdenv -f survey-collection.ini`` for the separate
sensor-to-survey-vehicle collection scenario.

Results
-------

.. figure:: media/comparison.png
   :align: center
   :width: 100%
   :alt: Contention prevents delivery and buffering adds about 12 s of queueing.

   Five runs per configuration. Only delivered records contribute
   to the delay breakdown. The wired hop is too short to see at this scale.

The direct-path, buffered, and mobile cases each deliver all eight
offered observations. In the contention case, the equal-power frames
overlap at the buoy and no observation reaches shore. The buffered
case retains successful acoustic receptions until the surface service
window opens. Its mean end-to-end delay rises from 0.971 s to 13.000 s.

The README lists the configuration changes and recorded metrics.
:download:`README <../README.md>`
The :download:`coastal observatory <../SurfaceObservatory.md>` comparison
uses the same workloads over separate wired UDP and VDE-TER shore paths.
