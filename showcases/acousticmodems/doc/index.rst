Fixed Acoustic Modem Timing
===========================

This showcase evaluates packet delivery for a fixed 32-byte telemetry service
over a synthetic 300 m underwater acoustic link. Each simulation run offers a
single 3.9 s packet, and a single seeded draw of the background noise power
determines whether that packet is decoded or lost.

.. figure:: delivery-sweep.png
   :align: center
   :alt: All quiet trials and 42 of 64 transition trials deliver. No noisy trial delivers.

   Delivery fractions with pointwise 95% Wilson intervals over
   64 seeds per configuration.

.. video:: acousticmodems-packets.mp4
   :width: 100%
   :align: center

   ``Quiet``, run 0. The recording extends the run to 37 s to show four modem
   transmissions. Each lasts 3.9 s and the final bit arrives 4.1 s after
   departure.

Predicting the Delivery Curve
-----------------------------

Begin by separating *emission duration* from *acoustic propagation delay*. A
packet whose transmission starts at :math:`t_0 = 1\text{ s}` and lasts
:math:`T_{\mathrm{tx}} = 3.9\text{ s}` finishes leaving the transducer at 4.9 s.
Its trailing edge then crosses 300 m of water at 1,500 m/s in
:math:`d / c = 300 / 1{,}500 = 0.2\text{ s}`, placing reception completion at

.. math::

   t_{\mathrm{end}} = t_0 + T_{\mathrm{tx}} + \frac{d}{c}
   = 1 + 3.9 + 0.2 = 5.1\text{ s}.

Even with continuous back-to-back transmissions and zero packet loss, sending
32 bytes every 3.9 s caps useful throughput at
:math:`(32 \times 8) / 3.9 \approx 66\text{ bit/s}`. Bringing the receiver
closer trims the 0.2 s travel time, but leaves that 66 bit/s service ceiling
completely unchanged.

Next, predict the middle point of the delivery curve analytically. The threshold
receiver requires a signal-to-noise ratio above
:math:`\gamma_{\mathrm{th}} = 14\text{ dB}` (:math:`10^{14/10} \approx 25.1` in
linear units). With :math:`P_{\mathrm{rx}} = 173.23\text{ pW}` of received
signal power, the packet succeeds if and only if the background noise power
:math:`N` remains below the critical threshold

.. math::

   N_{\max} = \frac{P_{\mathrm{rx}}}{\gamma_{\mathrm{th}}}
   \approx \frac{173.23\text{ pW}}{25.12} \approx 6.896\text{ pW}.

The entire ``Quiet`` noise interval lies below :math:`6.896\text{ pW}`
(guaranteed delivery), while the entire ``Noisy`` interval lies above it
(guaranteed loss). In the ``Transition`` configuration, noise power is drawn
uniformly across :math:`[1, 10]\text{ pW}`, so the theoretical delivery
probability is the fraction of that interval below :math:`N_{\max}`:

.. math::

   P(\mathrm{delivery}) = \frac{6.896 - 1}{10 - 1} \approx 0.655.

Across 64 independent trials, that probability predicts roughly 42 successful
deliveries. Because each run draws the noise level once and holds it constant,
sending additional packets inside the same run would merely repeat the same
channel outcome; independent seeded runs are what let us estimate the delivery
probability across the noise distribution.

Interpret the error bars as finite-sample uncertainty (95% Wilson intervals):
even observing 64 out of 64 successes in a black-box experiment leaves statistical
room for a small nonzero failure rate, whereas the threshold inequality above
proves analytically why every ``Quiet`` trial must succeed.

How the Experiment Isolates Reception
-------------------------------------

Picture an underwater sensor that periodically hands a fixed-size status block
to a low-rate acoustic modem. A fixed-duration modem accepts one service unit
and occupies the channel for a prescribed 3.9 s interval regardless of payload
details—there is no per-byte bitrate knob that shortens a smaller report. This
models a fundamentally different physical-layer contract than variable-length
packet transmission.

Open ``ModemTimingSweep.ned`` in ``showcases/acousticmodems`` to see the setup.
The traffic source feeds ``FixedModemTimingTx``, and on the receiving side a
``FixedAcousticModemRadio`` passes decoded frames through a validity filter
before reaching the sink. Service attempts are counted at the sender while
deliveries are counted after the filter, so each single-attempt seed contributes
a clean binary outcome (0 or 1) to the empirical delivery fraction.

The link uses a 1 µW transmitter centered at 11.52 kHz with a 4 kHz bandwidth,
and only the background noise distribution varies across configurations. Note
that drawing uniformly in linear picowatts assigns equal probability to equal
intervals of power; drawing uniformly in decibels instead would weight lower
noise values more heavily and alter the delivery fraction above.

Reproducing the 192 Trials
--------------------------

Enable ``AcousticModemTiming`` and build INET. From the showcase directory,
omit the run-number flag so each configuration executes all 64 seeded
repetitions:

.. code-block:: sh

   for c in Quiet Transition Noisy; do
       inet -u Cmdenv -c "$c" || exit 1
   done
   opp_scavetool x results/*.sca -F CSV-R \
       -f 'name =~ "packets:count" OR name =~ "serviceAttempts:count" OR (module =~ **.backgroundNoise AND name =~ power)' \
       -o /tmp/modem-sweep.csv
   python3 summarize.py /tmp/modem-sweep.csv --plot /tmp/modem-sweep.png

The summary script joins the attempt count, noise draw, and delivery outcome for
every run. Inspect the ``Transition`` samples straddling 6.896 pW first: a
deterministic threshold receiver produces a razor-sharp step between success and
failure at that boundary, whereas a probabilistic packet-error-rate receiver
could both succeed and fail at the very same SNIR.

**Try a different population.** Keeping the receiver unchanged, raise the lower
bound of the transition noise interval from 1 to 5 pW. Only
:math:`(6.896 - 5) / (10 - 5) \approx 38\%` of the new interval now falls below
the threshold, while each attempt still occupies 3.9 s on the channel—a
prediction you can verify directly with a fresh sweep.

The radio uses documented aggregate timing while the acoustic link and decoding
threshold are synthetic. See the :download:`README <../README.md>` for the full
link budget, scope, and reproduction commands.
