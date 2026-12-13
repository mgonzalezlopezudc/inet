Acoustic ALOHA and Slotted FAMA
===============================

Two stationary sensors send UDP observations to a common sink under
ALOHA and Slotted FAMA. The experiment pairs two source intervals and
two ranges across three relative source phases.

How a reservation buys a quiet interval
---------------------------------------

Consider two sources that can both reach the sink. Each has a local
view of the channel. Even if a source hears silence, a competing
signal may already be traveling toward the sink. A collision late in
a long data frame can waste most of its transmission time.

Slotted floor acquisition multiple access (FAMA) moves contention to
a request and a grant. A source first asks for the floor. A reply
from the receiver lets the winner send data and tells other listeners
to defer. Slot boundaries help nodes agree on when a reply could
arrive. At 150 m the request and reply alone spend 200 ms propagating
at 1,500 m/s. Add the durations of both control frames and any wait
for the next slot before budgeting time for data.

**What happens to the next observation?** With a 2 s interval at each
of two sensors, the aggregate offered rate is one observation per
second. If the average time to finish one exchange exceeds a second,
work accumulates. The receiver may still collect many records while
the queue drains after generation stops.

Read the delivery and delay panels together. A record saved from a
collision can spend a long time in the queue. A lost record contributes
nothing to a mean computed over delivered records.

Setting up a fair comparison
----------------------------

The sink sits between the two sources. At the shorter setting each
source is 150 m from the sink and the other source is 300 m away.
Doubling the range doubles both propagation times. This geometry is
important because a source can learn about a competitor indirectly
from a reply sent by the sink.

The UDP applications send to different ports at the same sink.
The two sink applications let us check whether a good total hides
one source receiving almost no service. Each observation contains
192 application bytes. Adding UDP and IPv4 gives 220 bytes, exactly
the configured MAC payload limit. Fragmentation would change the
number of contention attempts per observation.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 57-71

The first sensor starts at 1 s. The second starts at 1.35, 2 or
2.5 s. Each start choice is paired with a seed and repeated under
both access methods. Combining these three pairs with two ranges
and two offer intervals gives twelve runs per method. There are
three observations of each plotted condition. Treat these as a
comparison across selected starting phases. They do not sample all
possible arrival processes.

What happens after a failed request?
-------------------------------------

In the FAMA profile a source can back off and retry. A failed
reservation uses time even though no application data reaches the
receiver. The configured retry limit of three and the queue capacity
of eight packets bound the work a source can retain. A new observation
may arrive while the radio is still negotiating an older one.

Traffic generation stops at 21 s. The simulation continues to 240 s.
This explains how a mean delay greater than the entire generation
interval can appear in the results. Follow a late packet from its
creation through the queue, the reservation and the final data
transmission. The acoustic flight itself accounts for only 0.1 or
0.2 s of that final hop.

For a time-critical instrument, try adding a second criterion to
delivery. Count how many distinct observations arrived within one
offer interval of creation. Long waits that look harmless in a
final delivery total can dominate this measure. Keep the 240 s
observation horizon when comparing electrical energy, because
listening after traffic ceases still costs power.

Running the Showcase
--------------------

Enable ``AcousticReservationMacShowcases`` and run from
``showcases/acousticfama``.

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in Aloha Fama; do
       inet --debug -u Cmdenv -c "$config" -r 0..11 --result-dir="$result_dir" || exit 1
   done
   python3 summarize.py "$result_dir"

Results
-------

.. figure:: media/fama-delay.svg
   :align: center
   :width: 100%
   :alt: Slotted FAMA increases delivery and delay for each range and interval.

   Each row pairs the same three source phases. Delivery includes all
   runs. Mean delay excludes the ALOHA run with no deliveries in each pair.

At 150 m with 2 s between offers, delivery averaged 37% for ALOHA and
85% for Slotted FAMA. Mean delay among runs with deliveries was 0.893 s
and 72.054 s respectively. FAMA trades extra reservation traffic and
waiting time for higher delivery in this synthetic workload. The
observation horizon includes the queue-draining period.

Short-Range Tone Access
-----------------------

The short-range configurations compare ALOHA, Slotted FAMA and
synchronized binary tone access at 38 m and 75 m sensor-to-sink range.
Enable ``AcousticToneMac`` for the third profile. All three profiles
share the 25 kHz data band. The tone MAC uses a separate 11.52 kHz
contention band and includes the tone radios in its electrical energy
total.

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in AlohaShortRange FamaShortRange ToneShortRange; do
       inet -u Cmdenv -f tonecomparison.ini -c "$config" -r 0..11 --result-dir="$result_dir" || exit 1
   done
   python3 summarize.py --short-range "$result_dir"

At 75 m with 2 s between offers, the three paired runs averaged 97%
delivery for binary tone access and 85% for Slotted FAMA. At an 8 s
interval both delivered all offers, and the tone profile consumed
91.64 J compared with 83.48 J for Slotted FAMA. These values depend
on the configured electrical profiles and ideal synchronized clock.

The README reports all paired measurements.
:download:`README <../README.md>`
