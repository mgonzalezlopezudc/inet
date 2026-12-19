Imported Acoustic Channel Snapshots
===================================

A stationary seabed sensor transmits three packets to a surface buoy positioned
150 m directly above it. This showcase compares two ways of modeling that
underwater channel: an analytical control that computes direct-path propagation
and attenuation on the fly, and an imported replay that drives the link from
synthetic, time-indexed delay and power-gain snapshots for the same geometry.

.. video:: acousticchannels-packets.mp4
   :width: 100%
   :align: center

   ``ImportedReplay``, run 0. The third frame takes 120 ms to cross the link,
   up from 100 ms for the first two. All three take 300 ms to transmit.

What Does One Channel Snapshot Represent?
-----------------------------------------

Suppose the sensor emits a short acoustic pulse. Two observables immediately
characterize the channel: the arrival time of the first detectable wavefront
tells us the propagation delay, while the fraction of transmitted power reaching
the receiver tells us the path gain (or equivalently, the transmission loss).
Because these are independent link attributes, a channel replay file can vary
either one over time even when both endpoints remain completely stationary.

Along a straight 150 m path at a sound speed of :math:`c = 1{,}500\text{ m/s}`,
the direct propagation delay is

.. math::

   \tau = \frac{d}{c} = \frac{150\text{ m}}{1{,}500\text{ m/s}} = 0.100\text{ s}.

If a snapshot instead prescribes a delay of 120 ms, that travel time corresponds
to an *equivalent path length* of :math:`d_{\mathrm{eq}} = c\tau = 180\text{ m}`
at the same sound speed—representing a longer refracted or reflected acoustic
trajectory rather than a 30 m displacement of the sensor on the map.

Transmission loss is reported as a positive decibel quantity,
:math:`L_{\mathrm{dB}} = -10\log_{10}(G)`, where :math:`G` is the linear power
gain. When the loss changes by :math:`\Delta L_{\mathrm{dB}}`, the received
power scales by

.. math::

   \frac{G_{\mathrm{new}}}{G_{\mathrm{old}}} = 10^{-\Delta L_{\mathrm{dB}}/10}.

An increase of 3.010 dB therefore yields :math:`10^{-3.010/10} \approx 0.5`,
cutting the received power roughly in half and reducing the link margin by the
same 3.010 dB against a fixed noise floor.

**Try a boundary case.** Compare two packets departing just before and just
after a snapshot transition. A packet already in flight retains the channel
state selected at its departure, so always match each arrival back to its
departure timestamp before associating it with a row in the snapshot table.

Replaying the Same Transmission Twice
-------------------------------------

When an external acoustic propagation solver has already characterized the link
between a pair of instruments, repeating that expensive calculation for every
simulated packet is unnecessary. Instead, INET can replay the precomputed link
parameters directly, provided each table row unambiguously identifies the
endpoint pair and validity instant. Running the analytical model in parallel
gives a transparent baseline whose delay and loss can be verified by hand.

The test network connects a packet source to a transmitting radio and pairs a
receiving radio with a passive sink. Packets depart at 1, 6, and 11 s. Both
configurations transmit at :math:`P_{\mathrm{tx}} = 1\,\mu\text{W}` against
:math:`N = 1\text{ pW}` of in-band background noise, with no competing
transmissions (:math:`I = 0`). Isolating the link in this way makes it possible
to invert the recorded minimum SNIR directly into an observed power gain.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 6-16

``ImportedReplay`` inherits the endpoint layout from the time-indexed base
configuration and points the medium to the synthetic snapshot dataset. The
analytical control runs the exact same network over ``AcousticRadioMedium``,
computing geometric spreading, frequency-dependent Thorp absorption, and
distance-based delay directly. In the imported run, the table already
encapsulates the total effective gain; applying a second spreading loss on top
of the snapshot would double-count propagation through the water.

Recovering Gain from an Observed Packet
---------------------------------------

For an isolated constant-power frame with linear power gain :math:`G`, the
observed linear SNIR is :math:`\mathrm{SNIR} = G\,P_{\mathrm{tx}} / N`.
Solving for :math:`G` gives

.. math::

   G = \mathrm{SNIR} \cdot \frac{N}{P_{\mathrm{tx}}} = \mathrm{SNIR} \times 10^{-6}

for the configured :math:`1\,\mu\text{W}` transmitter and :math:`1\text{ pW}`
noise floor. A linear SNIR of 90, for instance, corresponds to a gain of
:math:`G = 0.000090` and a transmission loss of roughly 40.46 dB; halving that
ratio shifts the loss marker upward by about 3 dB.

To verify a replay recording end to end, pair each transmission start with its
corresponding reception start via the transmission identifier, and independently
verify the packet sequence arriving at the sink. Both checks are necessary: the
medium can deliver an attenuated signal to the receiving antenna even if the
receiver later discards the packet. Note also that while a snapshot row may
record a delay spread summarizing multipath dispersion, this replay mode applies
an effective single-arrival signal and does not stretch the frame's duration by
that spread.

When onboarding a new channel dataset, start with a single stationary link of
known delay and validate units, endpoint names, and gain sign conventions before
introducing node motion. The :doc:`mobile experiment <../../acousticmobilereplay/doc/index>`
extends this workflow with a second consistency check that cross-verifies node
positions at each departure.

Running the Showcase
--------------------

Enable ``AcousticChannelImportExamples`` and run from
``showcases/acousticchannels`` using the debug INET library and a Python
environment equipped with the OMNeT++ result API and Matplotlib:

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in AnalyticReplay ImportedReplay; do
       inet --debug -u Cmdenv -c "$config" -r 0 --result-dir="$result_dir" || exit 1
   done
   python plot_comparison.py "$result_dir" "$result_dir"

Results
-------

.. figure:: media/comparison.png
   :align: center
   :width: 100%
   :alt: Imported delay and loss increase at the third departure.

   The dashed line marks the snapshot change. At 1 s and 6 s, the two
   delay markers coincide even though the power losses differ.

All six packets arrive cleanly at the sink. In the analytical run, propagation
delay stays fixed at 100 ms throughout. In the imported run, the snapshot update
at 10 s takes effect before the third departure at 11 s, shifting the delay from
100 ms to 120 ms and raising the transmission loss from 40.458 dB to
43.468 dB—matching the prescribed table to the last digit.

The :download:`README <../README.md>` documents the calculation and links to the
source data.
