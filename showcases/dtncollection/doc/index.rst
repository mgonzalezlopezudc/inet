Disconnected Bundle Collection
==============================

In a delay-tolerant network (DTN), an end-to-end contemporaneous path between
source and destination may never exist. Instead, nodes rely on
*store-carry-forward* operation: each Bundle Protocol (BP) agent buffers
application data units in persistent storage until a scheduled or opportunistic
contact opens with the next hop.

In this showcase, a sensor generates a single observation at 1 s. Its UDP
contact with an intermediate relay opens at 5 s, and the relay holds the
resulting bundle in storage until its own contact with the shore receiver opens
at 25 s. Although the underlying wired PPP links remain physically connected
throughout the run, the contact plan governs exactly when each bundle agent is
permitted to submit data.

.. figure:: media/contact-windows.svg
   :align: center
   :width: 100%
   :alt: The short-lived bundle expires just after 16 s, before the second contact.

   Shading marks the two submission windows. Each trace follows the bundle to
   its next hop; in ``Delivered``, the relay buffers the bundle for nearly 20 s
   before the second contact opens.

.. video:: dtncollection-packets.mp4
   :width: 100%
   :align: center

   ``CollectionScheduled``, run 0. The two transmissions start 20 s apart. The
   relay holds the bundle between contacts even though each link takes less
   than 2 ms to carry it.

Building a Path in Time
-----------------------

Conventional IP routing searches for a path through space at a single instant.
DTN routing must instead construct a *causal path through time*. Formally, a
scheduled contact is a directed opportunity
:math:`c = (u, v, [t_{\text{start}}, t_{\text{end}}], R)` from sender :math:`u`
to receiver :math:`v` at nominal rate :math:`R`. A bundle can traverse a
subsequent contact only after it has arrived at that contact's sender:

.. math::

   t_{\text{arr}}(u \to v) \le t_{\text{end}}(v \to w)

Because intermediate storage decouples reception from onward transmission, the
two links never need to be open simultaneously. Temporal order, however, is
strictly binding—reversing the order of two otherwise identical contact windows
breaks the route.

Every bundle also carries an immutable creation timestamp :math:`t_{\text{create}}`
and lifetime :math:`L`, which fix a single network-wide expiration deadline:

.. math::

   t_{\text{exp}} = t_{\text{create}} + L

With creation at :math:`t_{\text{create}} = 1\text{ s}` and a lifetime of
:math:`L = 15\text{ s}`, the last valid tick everywhere in the network is 16 s;
at 16.001 s the bundle's age first exceeds its lifetime. When the relay
receives its copy at 5 s, roughly 11 s of validity remain, so a second contact
opening at 25 s arrives too late regardless of how fast the physical link is.

**Account for the last millisecond.** While the contact scheduler tracks a
59-byte encoded bundle, the wire also carries 28 bytes of UDP and IPv4 headers
plus 7 bytes of PPP framing—94 bytes in total. At a link rate of
:math:`R = 1\text{ Mbit/s}` with :math:`t_{\text{prop}} = 1\text{ ms}` of
propagation delay, the hop latency is:

.. math::

   \Delta t_{\text{hop}} = \frac{8 \times 94\text{ B}}{10^6\text{ bit/s}} + 1\text{ ms}
   = 0.752\text{ ms} + 1\text{ ms} = 1.752\text{ ms}

Consequently, the sink receives the bundle at 25.001752 s—1.752 ms after the
25 s submission. Accounting only for the single application payload byte would
miss almost the entire serialization overhead.

What the Bundle Agent Stores
----------------------------

Rather than requiring both hops to operate concurrently, the source, relay, and
receiver each run a Bundle Protocol agent capable of retaining an application
record across disconnections. At the application layer, the bundle is addressed
to a logical service endpoint; on each individual hop, the convergence layer
maps that bundle to a specific UDP peer.

.. figure:: media/qtenv-dtncollection.png
   :align: center
   :width: 580px
   :alt: Qtenv view of the DtnCollection network showing sensor, relay, receiver, and configurator connected by wired PPP links.

   The ``DtnCollection`` topology in Qtenv. Both wired PPP links remain in
   place throughout the simulation while the contact windows control when the
   bundle agents may submit traffic.

This separation between physical connectivity and scheduled submission is
central to the model: closing a contact window halts submissions by the bundle
agent while leaving the underlying wire intact. As a result, a packet capture
on the wire alone cannot distinguish an upstream agent that is buffering an
eligible bundle from one that has no data to send.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 31-37

Because the expiry check always evaluates the bundle's original creation
timestamp and lifetime, even a freshly received copy at the relay inherits the
same deadline. If both the source and the relay retain a copy of the same
bundle, those two copies can expire independently—meaning two expiry events in
the logs do not imply two distinct lost application records.

Inspecting a Store-and-Forward Bundle in Qtenv
----------------------------------------------

Run ``Delivered`` in Qtenv until ``5.002 s``—the instant Contact 1 opens—to
watch the convergence layer hand the serialized bundle across the first hop:

.. figure:: media/qtenv-dtn-bundle.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of Delivered at 5.002 s showing event #13 transmitting bundle from sensor (10.0.0.1:9010) to relay (10.0.0.2:9020) when Contact 1 opens.

   Live Qtenv view of ``Delivered`` at ``5.002 s``. Event ``#13`` at
   ``5.000 s`` sends ``bundle`` from ``sensor`` (``10.0.0.1:9010``) to
   ``relay`` (``10.0.0.2:9020``) over UDP/IPv4/PPP; ``relay`` now holds the
   bundle in storage until Contact 2 opens at ``25.000 s``.

Expanding the ``bundle`` packet in Qtenv's inspector exposes the layered wire
accounting derived earlier: a 7-byte PPP frame wrapping 20 bytes of IPv4,
8 bytes of UDP, and the 59-byte CBOR-encoded BPv7 bundle (containing the
Primary Block with destination EID ``dtn://sink/app``, creation timestamp
``1.000 s``, and lifetime, followed by the Payload Block).

Four Ways to Spend the First Contact
------------------------------------

The ``Collection`` experiments hold the workload constant while varying how
much topological and temporal knowledge the forwarding policy can use when the
first contact opens:

* **Static next hop** tells the source which neighbor to use, but gives it no
  visibility into when—or whether—that neighbor will reach the sink.
* **Blind replication** exploits outgoing opportunities without an end-to-end
  feasibility check, allowing multiple copies to compete for scarce contact
  capacity.
* **Spray** (Spray-and-Wait) bounds replication with a finite copy budget—here
  four credits and a two-attempt setting. Bounding copies limits overhead, yet
  still cannot predict whether a future contact will occur before expiration.
* **Scheduled forwarding** consults a directed contact plan and compares the
  next hop's future transmission window against :math:`t_{\text{exp}}` before
  spending the first contact.

To compare these policies cleanly, read the metrics in causal order: first
inspect the source's submitted bytes (two policies can both deliver zero
records while consuming very different amounts of contact capacity), next check
the relay's peak storage and expiry events, and finally verify the sink's count
of distinct delivered records. Whenever no record has arrived, the age of the
latest received record is undefined over that interval.

Running the Showcase
--------------------

Enable ``DtnCollectionShowcase`` and run from ``showcases/dtncollection``:

.. code-block:: sh

   inet -u Cmdenv -c Delivered -r 0
   inet -u Cmdenv -c Expired -r 0
   python3 summarize.py 'results/Delivered-#0.sca'
   python3 summarize.py 'results/Expired-#0.sca'

Results
-------

In ``Delivered``, both hops submit the 59-byte bundle and the sink receives it
at 25.001752 s. In ``Expired``, the relay's buffered copy expires before the
second contact opens. The summary script reports expiry counts, store
occupancy, delivery counts, and the interval with a valid age measurement
separately.

Can the Source Avoid a Wasted Transmission?
-------------------------------------------

In the ``Collection`` experiments, the first link is always open from 5 to
10 s. Now shift the second contact from 25–30 s to 42–44 s so that the bundle
will expire before the relay can forward it. Which policy can recognize at 5 s
that the transmission is futile?

.. figure:: figures/late.svg
   :width: 100%
   :alt: The first link opens from 5 to 10 seconds. The second opens at 25 seconds or at 42 seconds, after expiry.

   The shaded bars mark submission opportunities; their width represents
   contact duration rather than packet transmission time.

The source creates the bundle at 1 s with a 40 s lifetime. Because the model
evaluates bundle age in whole milliseconds and expires a bundle once its age
strictly exceeds the lifetime, the first expired tick is 41.001 s.

All four policies deliver the on-time offer, and all four miss the late one.
The decisive difference appears in the **source submission count**: static
routing, blind replication, and Spray each transmit once in the late run,
expending contact capacity on a doomed bundle. Scheduled routing inspects both
contacts, determines that no feasible path exists before 41.001 s, and submits
zero times—conserving link and relay storage resources even though the final
delivery count is identical.

.. code-block:: sh

   for policy in Static Blind Spray Scheduled; do
       for suffix in "" Late; do
           c="Collection$policy$suffix"
           inet --release -u Cmdenv -c "$c" -r 0 || exit 1
           python3 summarize.py "results/$c-#0.sca" --horizon-seconds 45
       done
   done

Next, follow :doc:`two observations sharing a contact <../../scheduledobservation/doc/index>`.

The README explains the per-hop accounting:
:download:`README <../README.md>`.
