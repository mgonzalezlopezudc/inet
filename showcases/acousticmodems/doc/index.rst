Fixed Acoustic Modem Timing
===========================

This showcase measures delivery for a fixed 32-byte service over a
synthetic 300 m acoustic link. The offered load is one 3.9 s packet
per run. A single seeded noise draw determines the reception
condition for that run.

.. figure:: delivery-sweep.png
   :align: center
   :alt: All quiet trials and 42 of 64 transition trials deliver. No noisy trial delivers.

   Delivery fractions with pointwise 95% Wilson intervals over
   64 seeds per configuration.

Predict the delivery curve
--------------------------

First separate the time spent emitting a packet from the time sound
takes to cross the water. A packet starting at 1 s finishes transmitting
at 4.9 s. The last part travels another 300 / 1,500 = 0.2 s, placing
successful completion at 5.1 s. Even with continuous service and no
loss, 32 × 8 bits per 3.9 s gives only about 66 useful bit/s. Moving
the receiver closer reduces travel time but leaves that service limit
intact.

Now predict the middle point on the plot. The receiver needs a signal
to noise power ratio above 14 dB, about 25.1 in linear units. With
173.23 pW of received signal, the largest tolerable noise power is
about 6.896 pW. The entire quiet interval lies below the boundary.
The entire noisy interval lies above it.

In the transition run the noise is uniform between 1 and 10 pW. The
fraction of that interval below the boundary is

.. math::

   P(\mathrm{delivery}) = \frac{6.896 - 1}{10 - 1} \approx 0.655.

That predicts about 42 successes in 64 trials. Each trial draws the
noise once. Sending more packets under the same draw would repeat the
same condition. Independent draws are what let this experiment estimate
the success probability across conditions.

Read the whiskers as uncertainty from sampling. Even 64 successes
leave room for a small failure probability in a population. The
threshold calculation explains why this specific quiet interval
guarantees success.

How the experiment isolates reception
-------------------------------------

Consider a sensor that always has a small status message ready. A
fixed-duration modem accepts one service unit and occupies the channel
for a prescribed interval. There is no per-byte rate knob in this
experiment that can make a short report finish sooner. That is a
different modeling choice from computing the transmission time from
the length of a variable-size frame.

Open ``ModemTimingSweep.ned`` in ``showcases/acousticmodems``. The
source feeds ``FixedModemTimingTx``. At the far end a
``FixedAcousticModemRadio`` feeds a validity filter before the sink.
Count a service attempt at the sender and a delivered packet only
after the filter. With one attempt per run these counts give a
particularly simple experiment. A seed contributes either a zero
or a one to the delivery fraction.

The link uses a 1 µW transmitter centered at 11.52 kHz and a 4 kHz
bandwidth. Only the background power distribution changes. A
uniform draw gives equal weight to equal intervals of power in
picowatts. Drawing uniformly in decibels would change the probability
calculation above. The seed selects the draw and the radio uses it
for the whole packet.

Reproduce the 192 trials
------------------------

Enable ``AcousticModemTiming`` and build INET. From the showcase
directory, leave the run selector unspecified so each configuration
executes all 64 repetitions.

.. code-block:: sh

   for c in Quiet Transition Noisy; do
       inet -u Cmdenv -c "$c" || exit 1
   done
   opp_scavetool x results/*.sca -F CSV-R \
       -f 'name =~ "packets:count" OR name =~ "serviceAttempts:count" OR (module =~ **.backgroundNoise AND name =~ power)' \
       -o /tmp/modem-sweep.csv
   python3 summarize.py /tmp/modem-sweep.csv --plot /tmp/modem-sweep.png

The summary joins the attempt, noise and delivery values from the
same run. Look first at the transition samples immediately on either
side of 6.896 pW. A sharp change here is what a threshold receiver
should produce. A model that draws a packet error outcome at a given
SNIR could sometimes deliver and sometimes lose packets under the
same noise level.

**Try a different population.** Keep the receiver unchanged and
move the lower endpoint of the transition interval from 1 to 5 pW.
Only (6.896 − 5) / (10 − 5), about 38%, of the new interval allows
delivery. The service time of each attempt remains 3.9 s. This
prediction concerns the synthetic population and can be tested with
a fresh set of runs.

The radio uses documented aggregate timing. The acoustic link and
threshold are synthetic. See the :download:`README <../README.md>` for
the link budget, scope, and reproduction commands.
