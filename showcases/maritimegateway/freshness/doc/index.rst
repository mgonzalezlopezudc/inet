When Every Reading Arrives but Some Arrive Late
================================================

A coastal observatory collects salinity measurements. The shore
operator needs a new reading within ten seconds of sampling. A wired
gateway and a terrestrial VHF data exchange (VDE-TER) gateway both
deliver all three readings. Do they provide the same service?

We will compare the age of the data on a continuously visible display
with the delivery delay of each individual measurement. The difference
becomes especially clear after the instrument stops reporting.

.. figure:: age.svg
   :width: 100%
   :alt: The wired display has a reading after 8 s and VDE-TER after 12.826 s. Both finish with a 25-second-old reading.

   Each dot marks a shore receipt. The gap before the first dot is
   time without a reading. The long final slope appears even though
   no packet is lost.

Three quantities to keep separate
----------------------------------

**Delivery delay** belongs to a particular observation. Subtract
the time it was generated from its first receipt at shore. A copy
of the same observation arriving later cannot improve that delay.

**Deadline success** belongs to the entire set of generated
observations whose deadlines have passed. Count a record as timely
if its first matching receipt occurs at or before generation plus
ten seconds. A missing reading and a late one both miss the target,
but they call for different investigations. A measurement created
just before a simulation ends may still have time left. Exclude
such unfinished cases from the denominator until their deadlines
have passed.

**Age of information** belongs to the display at an instant. Take the
current time and subtract the generation time of the newest reading
received so far. Between arrivals this age grows by one second per
second. A newer measurement makes the curve drop. An older observation
arriving out of order cannot make the display younger. Until the first
receipt the age is undefined. Report how much time has a reading
alongside any average over that time.

Setting up the comparison
-------------------------

A seabed instrument sends measurements over the same acoustic path to
the surface in both runs. Service at the buoy opens at 8 s. In the
wired case the buoy forwards a UDP datagram. In the radio case a
vessel submits an acknowledged short data request to the coast
station, which passes the recovered record to shore over UDP.

Both cases include a recorder at generation and final receipt. The
local service acknowledgment is deliberately outside this pair of
measurement points. Read the common source configuration first.

.. literalinclude:: ../../observatory-workload.ini
   :language: ini
   :lines: 5-17

The salinity source sends at 1, 6 and 11 s. Each 11-byte application
payload occupies 34 bytes with its observation header. The recorder
includes the original record bytes. This lets the analyzer distinguish
two readings with the same salinity value and verify that the contents
survived the journey.

Read the first drop in the plot
--------------------------------

At about 8 s the wired sink receives the reading made at 1 s. The
first displayed age is therefore about 7 s. One second later the
reading made at 6 s arrives. Just before that receipt the old value
was 8 s old. The new one is only 3 s old. The five-second drop is
the difference in generation times, even though only one second
separates the two arrivals.

On the VDE-TER path the first receipt occurs at 12.825853 s.
Its delay of 11.825853 s misses the deadline. The second arrives
at 15.705841 s, just inside its deadline of 16 s. The third arrives
at 17.305841 s. From then on both displays show the measurement made
at 11 s. At the end of the 36 s analysis interval they agree exactly,
with a reading 25 s old. Comparing just the final value would hide
the different experiences of the operators.

Change the sampling cadence
-----------------------------

The aquaculture workload sends four oxygen readings four seconds
apart. The offshore survey sends two temperature readings eight
seconds apart. The payloads also change. Compare the two services
within each workload to keep the application input constant.

.. list-table:: Distinct receipts within ten seconds, seed set 0
   :header-rows: 1

   * - Workload
     - Generated
     - Wired UDP
     - VDE-TER
     - Missing on either path
   * - Salinity
     - 3
     - 3
     - 2
     - 0
   * - Dissolved oxygen
     - 4
     - 4
     - 2
     - 0
   * - Temperature
     - 2
     - 2
     - 1
     - 0

The six runs offer nine observations per path. Four arrive late
over VDE-TER. The comparison describes the specified service windows
and submission schedule. Changing the first sampling time relative
to the opening could change the deadline counts immediately.

Reproduce the measurements
---------------------------

Enable ``MaritimeObservationGatewayExamples`` and
``MaritimeVdeGatewayShowcases`` with their dependencies. Build INET
in debug mode, load its environment and run from the INET root.
The recorder configurations run to 36.001 s so the analysis can
close the common horizon at 36 s.

.. code-block:: sh

   result_dir=$(mktemp -d)
   for workload in Observatory Aquaculture OffshoreSurvey; do
       for bearer in Udp VdeTer; do
           folder=showcases/maritimegateway
           if [ "$bearer" = VdeTer ]; then folder=showcases/maritimegatewayvde; fi
           config="Recorded$workload$bearer"
           capture="$result_dir/$config.csv"
           (cd "$folder" && inet --debug -u Cmdenv -f recorded-surface-observatory.ini \
               -c "$config" -r 0 --result-dir="$result_dir" \
               "--*.recorder.outputFile=\"$capture\"") || exit 1
           python3 examples/maritimegateway/scripts/observation_freshness.py \
               "$capture" --start 0 --horizon 36 --deadline 10 || exit 1
       done
   done

With Matplotlib installed, redraw the two age curves from the captures.

.. code-block:: sh

   python3 showcases/maritimegateway/freshness/plot.py "$result_dir" age.svg

**Try a failed last hop.** Run ``RecordedUnboundShorePort`` from
the VDE-TER recorder file with the same analyzer settings. The UDP
bridge sends to a port with no listening application. Look for three
successful radio completions, three missing readings and no defined
display age. The :doc:`bulk transfer experiment <../../../maritimegatewayvde/doc/index>`
uses a similar control to distinguish an incomplete object from an
expired one.
