Carrier Sensing and Simultaneous Transmissions
===============================================

Two senders sit 300 m apart at the same depth. A listener halfway between them
is 150 m from each sender. A signal takes 200 ms to reach the other sender
and 100 ms to reach the listener.

.. figure:: figures/contention-link.svg
   :width: 100%
   :alt: Each transmitter is 150 m from the listener and 300 m from the other transmitter.

   The middle node hears a transmission a full 100 ms before the other sender
   can sense it.

Why listening first can still fail
----------------------------------

Put yourself at sender 1 when sender 0 starts. For the next 200 ms
the local observations at sender 1 are identical to what they would
have been had sender 0 stayed silent. Listening longer before a
simultaneous start does nothing to close this interval. Both nodes
can complete the same idle test and act on it together.

Now move to the midpoint. Two simultaneous transmissions cover the
same 150 m and arrive together. With equal received power S, each
has an interference term of S from the other. Even with negligible
noise the ratio S / (S + N) approaches one, or 0 dB. A 3 dB threshold
requires roughly twice that ratio. Increasing both powers equally
cannot restore the missing margin.

Use the staggered start as a control. Check when the first signal
reaches the other sender relative to the end of its observation.
Then look for the extra wait caused by contention.

What does the sender actually measure?
--------------------------------------

The model uses half-duplex JANUS nodes and eight-byte baseline
packets. Node 2's application starts after the end of the run so it
can listen throughout. Nodes 0 and 1 both generate a new report every
five seconds. They differ initially only in when the first becomes
available. The following settings define the staggered case.

.. literalinclude:: ../../../examples/janus/omnetpp.ini
   :language: ini
   :lines: 32-40

A transmitter cannot inspect the queue of the other station. It
measures power in its own band. For fixed background sensing the
configured estimate is 1 pW. A window is energy-busy when the
mean power exceeds that estimate by 3 dB, a factor of about two.
The window has a duration of 100 ms. A brief high-power signal
and a weaker signal spanning the whole window can therefore
produce the same average.

Keep the two 3 dB decisions separate. The sender compares measured
channel power with background to decide whether to defer. The
listener compares a wanted signal with interference and noise to
decide whether it can decode. The same number in the configuration
answers two different questions at two different nodes.

Read a busy window backward
---------------------------

For the staggered start, node 0 begins at 2.2 s. Its signal first
reaches node 1 at 2.4 s. The interval from 2.4 through 2.5 s is
therefore the first full observation window containing that
signal. In a sample-hold plot the marker is placed at 2.5 s.
Interpreting the marker as the instant the sound arrived would
overestimate the range by a full 150 m.

After the channel clears, watch the transition from waiting for
idle to contention. The first idle measurement permits the access
procedure to continue. Transmission need not begin immediately.
This accounts for the gap between the last busy sample and the
diamond in the plot below.

To study a background that must be estimated, try
``inet -u Cmdenv -c AdaptiveBackground -r 0`` from ``showcases/janus``.
This is a two-node control with an idle initial observation. Open
``backgroundEstimate:vector`` at node 0. Its first value at 2.2 s is
about 1 pW and six frames reach the buoy in 30 s. Use the fixed
background cases below to isolate the effect of the sender offset.

Compare the start times
-----------------------

.. code-block:: sh

   inet -u Qtenv -c Contention
   inet -u Qtenv -c SimultaneousStart

In ``Contention``, ``node[0]`` queues its first packet at 0 s and transmits at
2.2 s. ``node[1]`` queues its packet at 0.5 s. Its initial observation ends
at 2.7 s, after the first signal reaches it at 2.4 s. The MAC records busy
windows ending at 2.5 through 3.5 s. The next window ends idle at 3.6 s
and the sender enters contention. It starts transmitting at 4.7 s in this run.

In ``SimultaneousStart``, both senders finish their initial observation
at 2.2 s and transmit before either can sense the other's signal. Both signals
reach the listener at 2.3 s. The receiver attempts the first arrival and
measures a minimum SNIR of about 0.998 as a linear ratio, below its configured
3 dB threshold. The two periodic senders remain synchronized in this run.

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

   A raised trace indicates a busy observation window. Diamonds mark sender
   1's first departure. The traces stop when that packet leaves the MAC.

.. figure:: figures/qtenv-contention.webp
   :alt: Qtenv at 2.3 seconds shows signals from opposite sides reaching the middle listener at the same time.

   Qtenv side view of ``SimultaneousStart`` at 2.3 s. Both signals reach
   ``node[2]`` in the middle after leaving the two outer nodes at 2.2 s.

In the recorded results, open ``energyBusy:vector`` for
``JanusNetwork.node[1].mac``. Each sample represents the average-power decision
for a 100 ms observation window and is timestamped at the end of the window.
Compare the samples against the two senders' first departure times. Use
``--cmdenv-log-level=debug`` for the minimum-SNIR decision.
