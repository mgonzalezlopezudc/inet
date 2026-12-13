From an Ocean Profile to a Simulated Channel
============================================

Two hydrophones hang at the same depth in calm water. A pulse from one can
reach the other directly or bounce off the surface. How can we keep the
timing and power predicted by an acoustic solver while running a network
simulation with many packets? Work through one link by hand, generate its
channel data offline and replay it in INET.

.. figure:: bellhop.svg
   :width: 100%
   :alt: Two endpoints 150 m apart at depth 10 m. The direct path is 150 m and the reflected path is about 151.33 m.

   The surface path has the same length as a straight path from a mirror
   source 10 m above the water. Depth is exaggerated for clarity.

Predict the first two arrivals
------------------------------

Start with the fixed request in ``examples/acousticchannels``. The local Z
axis points up. Both radios are 10 m below the surface. Sound speed is 1,500
m/s and the flat bottom is 1,000 m deep.

.. literalinclude:: ../../../../examples/acousticchannels/data/bellhop/generated-fixed-request.json
   :language: text
   :lines: 9-18

The direct arrival takes 150/1500 = 0.1 s. Reflect one endpoint across the
surface. The vertical difference becomes 20 m, and the length of the
reflected path is the square root of 150² + 20², about 151.327 m. Its delay
is roughly 100.885 ms. The two arrivals differ by about 885 µs.

The replay format represents the link by effective power gain, propagation
delay and a delay spread statistic. The spread describes the distribution of
arrival energy around its mean. For two equal contributions the root mean
square spread is half their separation. This explains why a value near 442
µs can coexist with an 885 µs arrival gap.

Run the experiment without the solver
-------------------------------------

The repository includes a prepared dataset. From
``showcases/acousticmobilereplay`` run the analytical link and its imported
counterpart. Both send three 16-byte application reports at 1, 6 and 11 s.

.. code-block:: sh

   for c in AnalyticFixedReplay GeneratedFixedReplay; do
       inet --release -u Cmdenv -f generated.ini -c "$c" -r 0 \
           --result-dir="results/$c"
   done

The generated case delivers three reports at the logger. Check
``logger.app[0] packetReceived:count`` in the scalar file. A successful
delivery count alone cannot identify which channel supplied the propagation
parameters.

Regenerate the data
-------------------

Use the external BELLHOP executable qualified in
``examples/acousticchannels/README.md``. Set ``solver`` to its absolute
path. From ``examples/acousticchannels`` use a fresh directory. The input
preparation step can run without the executable.

.. code-block:: sh

   out=$(mktemp -d)
   request=data/bellhop/generated-fixed-request.json
   python3 scripts/generate-bellhop-inputs.py "$request" "$out/inputs"
   python3 scripts/generate-bellhop-dataset.py "$request" "$out/fixed" --solver "$solver"
   python3 scripts/validate_channel_dataset.py "$out/fixed/playback"
   head -4 "$out/fixed/playback/links.csv"
   cd ../../showcases/acousticmobilereplay
   inet --release -u Cmdenv -f generated.ini -c GeneratedFixedReplay -r 0 \
       "--*.radioMedium.datasetDirectory=\"$out/fixed/playback\"" --result-dir="$out/run"

Inspect the link before trusting the packets
--------------------------------------------

At 11,520 Hz, the row from a to b gives 100.000001 ms, gain 0.0000881125 and
spread 0.442466 ms. The analytical model predicts nearly the same first
arrival with gain about 0.000516526. Agreement on travel time says very
little about received power.

The generator retains the solver inputs and arrivals for inspection. INET
uses the normalized link rows. This experiment does not resolve two separate
packets at the receiver. To see the effect of replacing one fixed row with a
sequence of snapshots, continue with
:doc:`../../../acousticmobilereplay/doc/index`.
