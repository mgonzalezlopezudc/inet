Fixed-Endpoint Acoustic Channel at an Observation Gateway
=========================================================

Two stationary sensors and a buoy run the same traffic and receiver
settings with two media. The direct-path control computes loss and
delay. The imported channel uses a synthetic fixed-endpoint table.

.. figure:: media/fixed-links.svg
   :align: center
   :width: 100%
   :alt: The two imported sensor-to-buoy links have equal delay and gain.

   The imported table assigns each uplink the same propagation delay.
   The Ethernet segment is outside the acoustic channel model.

Can two channels look identical at shore?
-----------------------------------------

Start with a link budget. In linear units the received power is
transmit power multiplied by the path gain. In decibels add the gain
to the transmit level, or subtract the positive loss. Subtract the
minimum acceptable receive level to find the remaining margin.

Suppose two links have margins of 3 and 9 dB and no competing packets.
Both can pass a sensitivity check. Reduce the transmit power by 5 dB
and the margins become −2 and 4 dB. Only one now passes. These are
illustrative margins. They show how to design a test that can reveal
a gain difference hidden by a binary delivery counter.

A delay measurement asks a different question. If the two channels
give the same travel time and frame duration, a successful packet can
arrive at precisely the same instant under either gain. Matching shore
times therefore checks the timing of this workload. To test the
imported loss values, compare powers at the buoy or sweep the transmit
level through the sensitivity boundary while holding noise fixed.

Constructing an independent reference
-------------------------------------

The chart has two sources, ``survey`` at (50, 50, −20) m and
``sensor`` at (250, 250, −20) m. The buoy is at (150, 150, 0) m.
Despite their different bearings both instruments have horizontal
offsets of 100 m along each axis and a vertical separation of 20 m.
The slant range is √(100² + 100² + 20²), about 142.829 m. Divide
by 1,500 m/s to predict 95.219 ms of propagation for either uplink.

The dataset covers three radios. For each transmitter there are two
possible receivers. This gives six directed paths. The equal delays
on the two uplinks do not apply to every pair. The two underwater
instruments are about 282.84 m apart. Confusing the instrument-to-
instrument path with an uplink would almost double the flight time.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 3-13

The second configuration inherits the first. Its medium reads
``data/synthetic`` and resolves each dataset endpoint to a radio
through ``endpointBindings``. The stationary hosts ignore changes
to display coordinates so that dragging an icon cannot silently
invalidate the file's geometry. The UDP sources, queue, Ethernet
link and shore application are common to both runs.

Inspect the dataset before the sink
------------------------------------

The file gives a power gain of 0.0003 at both 9,440 and 13,600 Hz.
That corresponds to about 35.23 dB of loss before antenna effects.
Linear interpolation between two equal values produces a flat
response across the nominal band. Delays are fixed over the 35 s
departure domain and the delay spread is zero. This removes two
possible sources of variation so the gain comparison is easy to
interpret.

Follow the first report from source 42. The time from application
generation to shore includes sending the packet, acoustic flight,
reception, forwarding and the wired leg. Subtract the 95.219 ms
prediction from the reported mean. About 876 ms remain. Assigning
the whole 0.971 s to propagation would imply a sound path of nearly
1.46 km in a scene only a few hundred meters across.

To test a changing channel, continue with
:doc:`../../acousticchannels/doc/index`. That study changes a
snapshot between departures while the endpoints stay fixed.

Running the Showcase
--------------------

Enable ``MaritimeImportedChannelShowcase`` and run from
``showcases/maritimegatewayimport``.

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in PairedDirect ImportedChannel; do
       inet --debug -u Cmdenv -c "$config" -r 0..4 --result-dir="$result_dir" || exit 1
   done
   python3 analyze_pair.py "$result_dir" --plot "$result_dir/comparison.png" > "$result_dir/metrics.csv"

Results
-------

Both cases deliver eight observations per run and have a mean
end-to-end delay of 0.971226 s. The prescribed imported delays match the
direct-path delays in this geometry. The gains differ, and both are
above the configured receiver threshold.

What would count as a failed replay?
------------------------------------

Read the paired measurements in layers. First confirm that each
source generated four records with the same identities in both runs.
Next compare the flight times at the buoy, then the received power
and finally the shore receipts. A mismatch in source identities
points to a workload change before any channel calculation. A
correct flight time with an unexpected power points to the gain
or its units. An unchanged reception trace followed by a different
shore delay points downstream of the acoustic medium.

In this fixture the five runs repeat the same prescribed path
properties. Repetition checks that the result survives the other
seeded choices in the experiment. It does not supply five field
measurements of ocean loss. For a sensitivity study, prepare
a second dataset with a known gain perturbation and a matching
manifest. Hold the endpoint coordinates and the departure domain
fixed. Check for the prescribed change at the buoy before interpreting
any difference at shore.

The README records the dataset provenance and validation.
:download:`README <../README.md>`
