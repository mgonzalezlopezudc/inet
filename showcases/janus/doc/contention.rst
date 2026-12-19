Carrier Sensing and Simultaneous Transmissions
==============================================

Listen-before-talk is the cornerstone of NATO JANUS (ANEP-87) medium access,
yet slow acoustic propagation creates a fundamental vulnerability window in
which two well-behaved senders can still collide. In this showcase, two senders
sit 300 m apart at the same depth with a passive listener halfway between them
(150 m from each). An acoustic signal therefore takes 100 ms to reach the
listener, but a full 200 ms to reach the competing sender.

.. figure:: figures/contention-link.svg
   :width: 100%
   :alt: Each transmitter is 150 m from the listener and 300 m from the other transmitter.

   Symmetric three-node geometry: the central listener hears a transmission a
   full 100 ms before the opposite sender can sense it.

.. video:: contention-packets.mp4
   :width: 100%
   :align: center

   ``SimultaneousStart``, run 0. Both transmitters start together. The paired
   arrows show overlapping signals at the listener, not two decoded packets.

Why listening first can still fail
----------------------------------

Place yourself at sender 1 at the exact instant sender 0 begins transmitting.
For the next :math:`\tau_{01} = 300\text{ m} / 1{,}500\text{ m/s} = 200\text{ ms}`,
the acoustic wavefront is still crossing the water between them, so sender 1's
local channel measurements are indistinguishable from complete silence.
Extending the initial listen period cannot close this 200 ms **CSMA blind
window**: if both senders finish their 2.2 s idle test together, both transmit
blindly into the channel.

Now shift perspective to the midpoint listener. Two simultaneous transmissions
traverse equal 150 m paths and arrive together at identical received power
:math:`S`. Each signal acts as co-channel interference against the other, so
even with negligible ambient noise :math:`N`, the signal-to-noise-plus-interference
ratio is bounded by

.. math::

   \text{SNIR} = \frac{S}{S + N} < 1 \quad (0\text{ dB}).

Because the receiver requires a 3 dB SNIR margin (a linear ratio of
approximately 2), neither packet can be decoded—and boosting both transmitters'
power equally leaves :math:`S/(S+N)` trapped below 0 dB.

The staggered-start configuration provides a clean control: check when sender
0's wavefront reaches sender 1 relative to the end of sender 1's 2.2 s initial
observation, and then trace the extra deferral and contention delay that
follows.

What does the sender actually measure?
--------------------------------------

The scenario uses half-duplex JANUS nodes exchanging eight-byte ANEP-87 baseline
packets (1.1 s on-air duration after a 2.2 s idle observation). Node 2's
application starts after the simulation ends so that it acts purely as a
listener, while nodes 0 and 1 each generate a new report every five seconds.
The only initial difference between the two experiments is whether the two
senders queue their first packet simultaneously or staggered in time; the
snippet below defines the staggered configuration.

.. literalinclude:: ../../../examples/janus/omnetpp.ini
   :language: ini
   :lines: 32-40

Because a transmitter cannot inspect its peer's queue, it relies on in-band
energy detection. Under fixed background sensing, the reference noise floor is
configured to 1 pW, and any 100 ms observation window whose mean power exceeds
that floor by 3 dB (roughly a factor of two) is declared energy-busy. Note that
because the detector integrates power over the full 100 ms window, a brief
high-power burst and a weaker signal spanning the entire window can yield the
same window average.

Keep the two 3 dB thresholds conceptually distinct: at the *sender*, a 3 dB
margin above the background estimate decides whether the channel is busy; at
the *listener*, a 3 dB SNIR margin above interference plus noise decides
whether a packet can be decoded. The same numerical threshold answers two
different physical questions at two different nodes.

Read a busy window backward
---------------------------

In the staggered run, node 0 begins transmitting at 2.2 s and its wavefront
arrives at node 1 at 2.4 s. The interval from 2.4 to 2.5 s is therefore the
first complete 100 ms observation window containing that signal. Because the
MAC records each window's decision at its *end* timestamp, the sample-hold
trace rises at 2.5 s—mistaking that 2.5 s marker for the wavefront's arrival
instant would overestimate the inter-sender range by a full 150 m.

Once node 0 finishes and the channel clears, watch the transition from waiting
for idle into random contention: the first idle window allows the access state
machine to proceed, but transmission does not start instantaneously, explaining
the gap between the last busy sample and sender 1's departure diamond in the
plot below.

To observe how JANUS handles an unknown noise floor, run
``inet -u Cmdenv -c AdaptiveBackground -r 0`` from ``showcases/janus``. In that
two-node control with an idle initial observation, ``backgroundEstimate:vector``
at node 0 settles at about 1 pW at 2.2 s and six frames reach the buoy in 30 s.
The fixed-background configurations below remove estimator dynamics so that the
sender start offset is the sole variable.

Compare the start times
-----------------------

.. code-block:: sh

   inet -u Qtenv -c Contention
   inet -u Qtenv -c SimultaneousStart

In ``Contention``, ``node[0]`` queues its first packet at 0 s and transmits at
2.2 s. ``node[1]`` queues its first packet at 0.5 s, so its 2.2 s initial
observation would finish at 2.7 s—after node 0's signal has already arrived at
2.4 s. Its MAC records busy windows ending at 2.5 through 3.5 s, measures an
idle window ending at 3.6 s, enters contention, and transmits cleanly at 4.7 s.

In ``SimultaneousStart``, both senders finish their 2.2 s observation at the
exact same instant and transmit within each other's 200 ms blind window. Both
signals arrive at ``node[2]`` at 2.3 s; attempting the first arrival yields a
minimum linear SNIR of about 0.998, well below the 3 dB threshold. Because both
sources are strictly periodic, they remain phase-locked in collision for the
entire run.

.. list-table::
   :header-rows: 1

   * - Configuration
     - First departure from node 0
     - First departure from node 1
     - Deliveries at node 2
   * - ``Contention``
     - 2.2 s
     - 4.7 s
     - 8
   * - ``SimultaneousStart``
     - 2.2 s
     - 2.2 s
     - 0

.. figure:: figures/contention.svg
   :alt: Sender 1 senses a busy period in the staggered run, then transmits later than in the simultaneous run. The listener receives eight versus zero packets.

   Busy-window trace for sender 1 (raised level indicates an energy-busy 100 ms
   window) with diamonds marking sender 1's first departure. Each trace stops
   when that packet leaves the MAC.

.. figure:: figures/qtenv-contention.webp
   :alt: Qtenv at 2.3 seconds shows signals from opposite sides reaching the middle listener at the same time.

   Qtenv side view of ``SimultaneousStart`` at 2.3 s, showing simultaneous
   wavefronts from the two outer transmitters colliding at ``node[2]``.

In the recorded scalar and vector results, inspect ``energyBusy:vector`` on
``JanusNetwork.node[1].mac``—each sample reflects the average-power decision
for a 100 ms window timestamped at the window's end—and compare it against both
senders' departure times. Pass ``--cmdenv-log-level=debug`` to inspect the
receiver's minimum-SNIR decoding decision directly.
