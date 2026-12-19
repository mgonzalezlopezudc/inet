Fixed-Endpoint Acoustic Channel at an Observation Gateway
=========================================================

Two stationary seabed sensors transmit identical telemetry to a surface buoy
under two acoustic channel models: a direct-path analytical control that
computes propagation delay and path loss from geometry, and an imported channel
that replays a synthetic fixed-endpoint table.

.. figure:: media/fixed-links.svg
   :align: center
   :width: 100%
   :alt: The two imported sensor-to-buoy links have equal delay and gain.

   The imported table assigns identical propagation delay and gain to both
   uplinks. The shore Ethernet segment lies outside the acoustic channel model.

.. video:: maritimegatewayimport-packets.mp4
   :width: 100%
   :align: center

   ``ImportedChannel``, run 0. Compare the two acoustic paths into the buoy.
   Both have the same 95.219 ms travel time in this dataset.

Can Two Channels Look Identical at Shore?
-----------------------------------------

Begin with the link budget. In linear units, received power is the product of
transmit power and channel power gain, :math:`P_{\text{rx}} = P_{\text{tx}} G`.
In decibels, the remaining receiver margin above sensitivity
:math:`P_{\text{sens,dBm}}` is:

.. math::

   M_{\text{dB}} = P_{\text{tx,dBm}} - L_{\text{dB}} - P_{\text{sens,dBm}},
   \qquad L_{\text{dB}} = -10 \log_{10}(G)

Suppose two links have margins of 3 dB and 9 dB with no interfering packets:
both clear the sensitivity threshold and deliver 100% of frames. Lowering
transmit power by 5 dB shifts those margins to −2 dB and 4 dB, so only one
link survives. These illustrative margins highlight a classic pitfall: a binary
delivery counter at shore hides gain differences whenever both channels operate
above threshold.

End-to-end timing asks a separate question. If both models assign the same
flight time and frame duration, a packet that clears the sensitivity check
arrives at the exact same instant under either gain. Matching shore arrival
times therefore validates the *timing* of the imported channel, whereas
verifying its *loss* values requires inspecting received power at the buoy or
sweeping transmit power across the sensitivity boundary at fixed noise.

Constructing an Independent Reference
-------------------------------------

The geometry places ``survey`` at :math:`(50, 50, -20)\text{ m}`, ``sensor`` at
:math:`(250, 250, -20)\text{ m}`, and the surface buoy at
:math:`(150, 150, 0)\text{ m}`. Although the two instruments sit on opposite
bearings, both share identical horizontal offsets
(:math:`|\Delta x| = |\Delta y| = 100\text{ m}`) and vertical separation
(:math:`|\Delta z| = 20\text{ m}`), giving a slant range and nominal acoustic
flight time at :math:`c = 1500\text{ m/s}` of:

.. math::

   d = \sqrt{100^2 + 100^2 + 20^2} \approx 142.829\text{ m},
   \qquad
   \tau = \frac{d}{c} \approx 95.219\text{ ms}

Because the dataset covers three radios, there are :math:`3 \times 2 = 6`
directed paths in total. The symmetry of the two uplinks does not hold for
every pair: the two seabed instruments are separated by roughly 282.84 m, so
confusing the sensor-to-sensor path with an uplink would nearly double the
predicted flight time.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 3-13

``ImportedChannel`` inherits ``PairedDirect``, substituting an imported medium
that loads ``data/synthetic`` and maps dataset endpoints to radios via
``endpointBindings``. Stationary hosts ignore GUI display-coordinate changes so
dragging an icon in Qtenv cannot silently break geometric consistency with the
table. The UDP sources, gateway queue, Ethernet link, and shore sink remain
identical across both runs.

Inspecting the Dataset Before the Sink
--------------------------------------

The imported table prescribes a power gain of :math:`G = 0.0003` at both
9,440 Hz and 13,600 Hz, corresponding to
:math:`L_{\text{dB}} = -10\log_{10}(0.0003) \approx 35.23\text{ dB}` of path
loss before antenna effects. Linear interpolation between two equal endpoints
yields a flat response across the nominal band, while delays remain constant
over the 35 s departure domain with zero delay spread. Holding frequency
selectivity and dispersion constant isolates the gain and delay comparison.

Tracing the first report from source 42 also guards against misinterpreting
total latency. Subtracting the 95.219 ms acoustic flight time from the
0.971226 s mean end-to-end delay leaves roughly 876 ms spent in channel access,
frame serialization, gateway forwarding, and the wired leg. Attributing the
full 0.971 s to propagation would imply an acoustic path of nearly 1.46 km in a
basin only a few hundred meters wide.

To study a time-varying imported channel where snapshots evolve between
departures while endpoints stay fixed, continue with
:doc:`../../acousticchannels/doc/index`.

Running the Showcase
--------------------

Enable ``MaritimeImportedChannelShowcase`` and run from
``showcases/maritimegatewayimport``:

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in PairedDirect ImportedChannel; do
       inet --debug -u Cmdenv -c "$config" -r 0..4 --result-dir="$result_dir" || exit 1
   done
   python3 analyze_pair.py "$result_dir" --plot "$result_dir/comparison.png" > "$result_dir/metrics.csv"

Results
-------

Both ``PairedDirect`` and ``ImportedChannel`` deliver all eight observations
per run with an identical mean end-to-end delay of 0.971226 s. The prescribed
imported delays match the direct-path geometry exactly; although the two models
assign different gains, both sit comfortably above the configured receiver
sensitivity threshold.

What Would Count as a Failed Replay?
------------------------------------

Diagnose paired runs layer by layer:

1. Verify that each source generated four records with identical *(source,
   sequence)* pairs in both runs—any mismatch signals a workload divergence
   upstream of the channel.
2. Compare acoustic flight times and received powers at the buoy—a matching
   flight time with unexpected power points to the gain table or its units.
3. Compare shore receipts—an unchanged buoy reception trace paired with a
   shifted shore delay isolates the difference downstream of the acoustic
   medium.

In this fixture, the five repetitions (``-r 0..4``) replay the same prescribed
channel table to confirm invariance against other seeded random choices; they
do not represent five independent ocean measurements. For a gain sensitivity
study, generate a second dataset with a known gain perturbation and matching
manifest while holding coordinates and departure times fixed, and verify the
power shift at the buoy before interpreting any change at shore.

The README documents dataset provenance and validation:
:download:`README <../README.md>`.
