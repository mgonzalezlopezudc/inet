Acoustic ALOHA and CSMA
=======================

Two collocated sensors send periodic UDP traffic to a receiver 150 m
away. Each ALOHA and CSMA pair uses the same geometry, noise, power,
offer interval, and initial source phases.

Draw the intervals at the receiver
----------------------------------

ALOHA lets each source start when it has a packet. Carrier sense
multiple access (CSMA) adds a local test for a busy channel. The
receiver, however, makes its decision from signals arriving **there**.
Shift each transmission interval to the right by its own propagation
time before looking for overlap.

For example, take two 1 s transmissions starting at 0 and 0.8 s.
With 100 ms of travel on both paths the receiver sees them from 0.1
to 1.1 s and from 0.9 to 1.9 s. They overlap for 0.2 s. The shared
travel time shifts both intervals equally. Whether overlap destroys a
packet depends on the receiver and the relative powers.

.. figure:: figures/overlap.svg
   :width: 100%
   :alt: Each arrival is shifted 100 ms from its send. The sink hears both signals from 0.9 to 1.1 s.

   Worked example with 1 s frames. Read vertically at any instant to
   see which signals are on the air and which have reached the sink.
   The four bars illustrate the calculation above.

Here the sensors are together and can hear each other quickly. A
carrier check can often catch the first transmission in time for the
second sender to defer. Moving the sensors far apart would open a
period in which both could sense silence while a signal was traveling
between them.

Periodic sources also remember their relative phase. Two unlucky
starts can repeat the same overlap each period. That is why the runs
pair the starting phases across protocols. A formula derived for
independent random arrivals would miss this repetition.

The two-source experiment
-------------------------

The ``SharedChannel`` network has two UDP sources, a single sink and
one acoustic medium. The source symbols are drawn apart so they can be
inspected separately. Both mobility modules give the sources the same
physical coordinates. The receiver sits 150 m away. Keeping both paths
equally long avoids giving one source an earlier arrival simply because
it is closer.

Each application sends 72 bytes. The IP and UDP headers add 28 bytes.
The ALOHA profile uses a 23-byte MAC header. The CSMA profile uses
a 17-byte header and a four-byte frame check sequence. They share the
same physical header and preamble. At 1,000 bit/s the two-byte
difference accounts for just 16 ms. The more important difference
is when a packet may begin.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 46-54

Follow the first request through the queue in each configuration.
The measured MAC types provide the statistics used in the comparison.
With immediate access a second packet may destroy an ongoing reception.
With carrier sensing the second source can wait, then contend again.
Deferral trades time in a queue for a chance of successful reception.
The waiting application still generates its next observation on time.

Estimate saturation before running
-----------------------------------

The ALOHA frame occupies 1.18 s including the physical header and
preamble. With an interval of T seconds, two sources offer about
2 × 1.18 / T seconds of transmission per second. At 5 s this is
0.472. At 2 s it is 1.18. Even a perfect schedule cannot fit the
second workload into one channel indefinitely at that frame duration.
CSMA can reduce overlap without creating additional channel time.

The first send time of each source is uniform between 1 and 3 s.
The two applications have their own random streams so that extra
random draws for channel access do not silently change the workload.
Each of the three intervals is repeated ten times per profile.
Generation stops at 90 s and the simulation ends at 120 s. That
extra half minute lets queued work complete. A result measured
at the instant generation stops would answer a different question.

Use the delivery fraction to ask how much of the offered load made
it through. Then inspect delay and energy per delivered byte. If a
run has no receipts, the denominator of the latter is zero. Keep that
failure visible in the delivery plot even though the cost per byte
cannot be averaged for that run.

Running the Showcase
--------------------

Enable ``AcousticNetworkingShowcases`` and run from
``showcases/acousticnetwork``. The analyzer uses Matplotlib and SciPy.

.. code-block:: sh

   inet --debug -u Cmdenv -c Aloha -r 0..29
   inet --debug -u Cmdenv -c Csma -r 0..29
   python3 analyze.py results --output analysis

Results
-------

.. figure:: media/csma-delivery.svg
   :align: center
   :width: 100%
   :alt: CSMA delivers a larger share of packets at all three offer intervals.

   Means and 95% Student-t intervals across ten runs per setting.
   The two widest intervals extend below zero because the symmetric
   calculation does not constrain the bounds to the range of a ratio.

At the 5 s offer interval, the mean delivery ratio was 0.30 for ALOHA
and 1.00 for CSMA across ten runs per MAC. At 2 s it was approximately
0.004 and 0.682 respectively. The summary reports 95% Student-t
intervals across runs. Delay and energy per delivered byte are
undefined in runs without a delivery.

The README gives the complete results and the analysis method.
:download:`README <../README.md>`
