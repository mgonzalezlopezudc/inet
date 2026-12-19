From Signal Quality to Packet Delivery
======================================

Two underwater receivers hear identical packets at the exact same received
power. A deterministic threshold receiver accepts every packet that clears its
decision boundary, whereas a receiver backed by a packet error rate (PER) table
drops a fraction of packets stochastically even under completely steady channel
conditions. How can you verify that a PER-based receiver faithfully implements
its configured error probabilities?

.. figure:: reception.svg
   :width: 100%
   :alt: Out of 10,000 attempts the three tables give 1,022, 5,011 and 8,994 failures.

   Bars show the observed failure fractions with seed 42. Each vertical
   mark gives the configured probability. These profiles are synthetic.

.. video:: reception-packets.mp4
   :width: 100%
   :align: center

   ``SyntheticPer05``, run 0. The radio decodes frames 3 and 6 but fails on
   frames 4 and 5. This short sequence illustrates individual outcomes, not
   the error rate of the full run.

Starting at the Correct Denominator
-----------------------------------

Before a receiver can succeed or fail at decoding, it must first *attempt*
reception—a decision governed by receiver sensitivity, frequency tuning, and
radio operating state. Empirical PER profiles therefore specify a conditional
failure probability given an active reception attempt:

.. math::

   \mathrm{PER}(\mathrm{SNIR}) = P(\text{decoding error} \mid \text{reception attempt}).

Mixing up the denominator skews validation immediately. If 100 packets arrive,
only 80 trigger reception attempts, and 8 of those fail decoding, the measured
conditional PER is :math:`8 / 80 = 0.10`, whereas the end-to-end loss visible at
the application layer would be :math:`28 / 100 = 0.28` even if no other drops
occurred.

In general, an empirical PER table maps observed SNIR values to decoding-error
probabilities. The validation tables used here intentionally assign the same
constant probability across both ends of the SNIR range so that decision and
random-sampling logic are isolated cleanly: raising transmit power inside the
table's domain cannot lower the error probability in this control.

.. literalinclude:: ../../../../tests/validation/acoustic/per01.csv
   :language: text

Running Three Controlled Trials
-------------------------------

Enable ``AcousticPerValidation`` along with its dependencies and run the three
synthetic profiles from ``tests/validation/acoustic``. Each configuration sends
40-bit payloads every half second across a 150 m link at 400 bit/s; the profile
metadata specifies a 136-bit physical frame evaluated using the mean SNIR over
the entire reception window.

.. code-block:: sh

   for c in SyntheticPer01 SyntheticPer05 SyntheticPer09; do
       inet --release -u Cmdenv -c "$c" -r 0 --result-dir=results/per
   done
   grep 'receiver.receiver "PER ' results/per/*.sca

Check the module path carefully when extracting scalars: the transmitting node
also exports receiver statistics (with zero attempts), and the passive sink
consumes valid packets without tracking physical-layer bit errors, so its drop
counter cannot substitute for radio-level PER counts.

How Close Is Close Enough?
--------------------------

For :math:`n = 10{,}000` independent Bernoulli reception trials with failure
probability :math:`p`, the total number of failures follows a binomial
distribution with mean and standard deviation

.. math::

   \mu = n p, \qquad \sigma = \sqrt{n p (1 - p)}.

At :math:`p = 0.1`, this yields :math:`\mu = 1{,}000` and
:math:`\sigma = \sqrt{10{,}000 \times 0.1 \times 0.9} = 30`; the observed
1,022 failures sit less than one standard deviation above the mean. At
:math:`p = 0.5`, the standard deviation is :math:`\sigma = 50` and the observed
deviation of 11 failures (5,011 versus 5,000) lies well within expected sampling
fluctuation.

Each bar in the figure comes from a single run using the same seed across all
three probability levels, confirming the receiver's sampling behavior across
low, moderate, and high error regimes. Characterizing a real hardware modem's
empirical PER curve, by contrast, requires independent measurements across
calibrated SNIR levels, frame lengths, and operating modes.

Following the Consequence into JANUS
------------------------------------

From the repository root—with the INET protocol test runner available and a
release build containing ``JanusPer``—run the seven JANUS reception cases:

.. code-block:: sh

   opp_run_protocol_tests --load ./inet.opp -p inet -m release --no-build \
       -w '^tests/protocol/janus$' -f 'JanusPerReception\.test$'

Open ``tests/protocol/janus/JanusPerReception.test`` to trace how physical-layer
PER outcomes propagate up into protocol behavior: case 0 delivers the frame to
the application without a random draw, case 1 records a decoding error with no
delivery and one reply, and case 2 performs one random draw and delivers the
frame. The test tracks replies separately because decoding a JANUS reservation
alters whether a station subsequently transmits. Notice also that the JANUS
profile specifies a 64-bit frame and minimum-SNIR aggregation—reusing the 40-bit
validation table without checking its metadata would silently invalidate the
experiment.
