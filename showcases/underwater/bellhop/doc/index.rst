From an Ocean Profile to a Simulated Channel
============================================

Two hydrophones are suspended at the same depth in calm water. An acoustic pulse
leaving one can reach the other along a straight direct path or bounce off the
sea surface along a slightly longer reflected path. How do we preserve the
arrival timing and power predicted by a ray-tracing solver like BELLHOP while
still running fast network simulations with many packets? This showcase walks
through one link by hand, generates its channel dataset offline, and replays it
inside INET.

.. figure:: bellhop.svg
   :width: 100%
   :alt: Two endpoints 150 m apart at depth 10 m. The direct path is 150 m and the reflected path is about 151.33 m.

   The surface path has the same length as a straight path from a mirror
   source 10 m above the water. Depth is exaggerated for clarity.

.. video:: bellhop-packets.mp4
   :width: 100%
   :align: center

   ``GeneratedFixedReplay``, run 0. Each arrow follows a complete transmission
   through the generated channel. The direct and reflected paths carry the
   same frame.

Predicting the First Two Arrivals
---------------------------------

Start with the fixed-geometry request in ``examples/acousticchannels``. In the
local coordinate frame, the :math:`Z` axis points upward from the sea surface:
both radios sit 10 m below the surface (:math:`z = -10\text{ m}`), separated
horizontally by :math:`d = 150\text{ m}`, over a flat seabed 1,000 m deep with
constant sound speed :math:`c = 1{,}500\text{ m/s}`.

.. literalinclude:: ../../../../examples/acousticchannels/data/bellhop/generated-fixed-request.json
   :language: text
   :lines: 9-18

The direct eigenray travels :math:`d_1 = 150\text{ m}` in
:math:`\tau_1 = 150 / 1{,}500 = 0.1\text{ s}`. By the method of images, the
surface-reflected eigenray has the same length as a straight line from a mirror
source 10 m above the water, giving a vertical offset of :math:`2z = 20\text{ m}`:

.. math::

   d_2 = \sqrt{150^2 + 20^2} \approx 151.327\text{ m}, \qquad
   \tau_2 = \frac{d_2}{c} \approx 100.885\text{ ms}.

The two arrivals are therefore separated by
:math:`\Delta\tau = \tau_2 - \tau_1 \approx 885\,\mu\text{s}`.

INET's replay format summarizes the multipath impulse response using three
quantities: effective power gain, first-arrival propagation delay, and root-mean-square
(RMS) delay spread,

.. math::

   \sigma_\tau = \sqrt{\frac{\sum_i P_i (\tau_i - \bar{\tau})^2}{\sum_i P_i}},

where :math:`\bar{\tau}` is the power-weighted mean arrival time. For two
equal-power arrivals separated by :math:`\Delta\tau`, each lies
:math:`\Delta\tau / 2` from the mean, so :math:`\sigma_\tau = \Delta\tau / 2`.
That immediately explains why a delay spread near 442 µs coexists with an 885 µs
gap between the direct and surface-reflected rays.

Running the Experiment Without the Solver
-----------------------------------------

Because the repository ships with a precomputed dataset, you can compare the
analytical link against its BELLHOP-generated counterpart immediately without
installing the external solver. From ``showcases/acousticmobilereplay``, run
both fixed configurations, each of which sends three 16-byte application reports
at 1, 6, and 11 s:

.. code-block:: sh

   for c in AnalyticFixedReplay GeneratedFixedReplay; do
       inet --release -u Cmdenv -f generated.ini -c "$c" -r 0 \
           --result-dir="results/$c"
   done

Inspect ``logger.app[0] packetReceived:count`` in the scalar files: the
generated case delivers all three reports, illustrating once again that a
packet delivery count alone cannot reveal which channel model supplied the
underlying propagation parameters.

Regenerating the Data
---------------------

To regenerate the dataset from scratch, obtain the external BELLHOP executable
qualified in ``examples/acousticchannels/README.md`` and point ``solver`` to its
absolute path. Working from ``examples/acousticchannels`` with a fresh output
directory (note that the input-preparation script itself runs without the
solver):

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

Inspecting the Link Before Trusting the Packets
-----------------------------------------------

At 11,520 Hz, the generated table row from ``a`` to ``b`` reports a delay of
100.000001 ms, an effective power gain of 0.0000881125, and an RMS delay spread
of 0.442466 ms. Although the analytical model predicts virtually the same
first-arrival travel time, its power gain is roughly 0.000516526—nearly six
times larger. Close agreement on propagation delay says very little about
received signal power.

The generator preserves both the raw BELLHOP inputs and individual eigenray
arrivals for auditing, while INET consumes the normalized link rows without
resolving separate multipath copies at the receiver. To see how a single fixed
row generalizes to a time-indexed sequence of snapshots for moving platforms,
continue with :doc:`../../../acousticmobilereplay/doc/index`.
