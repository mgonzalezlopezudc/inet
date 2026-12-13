Disconnected Bundle Collection
==============================

A source generates one record at 1 s. A UDP contact opens at 5 s and a
relay retains the bundle until its contact with the sink opens at 25 s.
The contacts control when the agents can submit data over the wired PPP
links.

.. figure:: media/contact-windows.svg
   :align: center
   :width: 100%
   :alt: The short-lived bundle expires just after 16 s, before the second contact.

   Shading marks the two submission windows. Each line follows the
   bundle to its next hop. The relay waits nearly 20 s in ``Delivered``.

Build a path in time
--------------------

Lay the contacts out from left to right. A bundle can use the next
link only after it has reached that link's sender. The two links
need never be open together. Storage at the relay connects a reception
during one window to a transmission during a later one. Reversing the
order of two otherwise identical windows can break the route.

A lifetime belongs to the original record. With creation at 1 s and
a lifetime of 15 s the last valid tick is 16 s everywhere. At
16.001 s the age first exceeds the lifetime. The relay has
roughly 11 s left when it receives the first copy. A second contact at
25 s is already too late, however fast the physical link might be.

**Account for the last millisecond.** The contact scheduler sees a
59-byte bundle. The wire also carries 28 bytes of UDP and IPv4 headers
and 7 bytes of PPP framing. At 1 Mbit/s the resulting 94 bytes require
752 µs. Add 1 ms of propagation and the sink receives the bundle
1.752 ms after the 25 s submission. Counting just the one application
byte would miss almost the entire serialization cost.

What the bundle agent stores
----------------------------

A continuously connected route would require both hops to work
together. Here a source, a relay and a receiver run Bundle Protocol
agents. Each agent can retain an application record while its next
hop is unavailable. At the application boundary the destination is
a service endpoint. On an individual hop the convergence layer
transfers the serialized bundle to a particular UDP peer.

This distinction is visible in the model. The PPP links are present
throughout the experiment. The contact windows enable submissions
by the agents. Closing a window leaves the underlying wire in place.
A wired packet trace alone cannot reveal whether the upstream agent
was holding an eligible bundle or had no work to do.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 31-37

Follow the first bundle's creation timestamp at the relay. The
expiry check uses the original lifetime even though the relay has
only just received its copy. A retained copy at the source and a
retained copy at the relay may therefore expire independently.
Two expiry events do not imply two distinct application losses.

Four ways to spend the first contact
------------------------------------

The later collection runs keep the workload fixed and vary the
information available to the forwarding policy. A **static next hop**
tells the source which neighbor to use. It does not tell it when
that neighbor can reach the sink. **Blind replication** uses outgoing
opportunities without an end-to-end feasibility calculation. It can
increase the number of copies competing for contact time.

**Spray** gives a bundle a limited replication budget. Here four
credits and a two-attempt setting bound replication. Limiting copies
controls cost but cannot establish whether a future contact will
occur soon enough. **Scheduled forwarding** reads a directed contact
plan. It can compare the next hop's future transmission time with
the bundle deadline before spending the first opportunity.

For the comparison, inspect the source's submitted bytes first.
Two policies can both deliver zero records while using different
amounts of contact capacity. Next check the relay's peak storage
and expiry events. Finally read the sink's count of distinct records.
If nothing has arrived, the age of the latest received record is
undefined for that interval. The figure below gives a useful first
test for each policy.

Running the Showcase
--------------------

Enable ``DtnCollectionShowcase`` and run from ``showcases/dtncollection``.

.. code-block:: sh

   inet -u Cmdenv -c Delivered -r 0
   inet -u Cmdenv -c Expired -r 0
   python3 summarize.py 'results/Delivered-#0.sca'
   python3 summarize.py 'results/Expired-#0.sca'

Results
-------

In ``Delivered``, both hops submit the 59-byte bundle and the sink
receives it at 25.001752 s. In ``Expired``, the relay's copy expires
before the second contact. The analyzer separately reports expiry,
store occupancy, delivery, and the interval with a valid age measurement.

Can the source avoid a wasted transmission?
-------------------------------------------

In the ``Collection`` experiments the source can send at 5 s in every
run. Move the second contact from 25–30 s to 42–44 s. The bundle will
expire before the relay can send it onward. Which policy can tell at 5 s?

.. figure:: figures/late.svg
   :width: 100%
   :alt: The first link opens from 5 to 10 seconds. The second opens at 25 seconds or at 42 seconds, after expiry.

   The bars mark opportunities to submit a bundle. Their width shows
   the length of the contact, not the transmission time.

The source creates the bundle at 1 s with a 40 s lifetime. The model
checks age in whole milliseconds and expires a bundle once its age
exceeds the lifetime. The first expired tick is therefore 41.001 s.

All four policies deliver the on-time offer. All miss the late one.
The difference is visible in the **source submission count**. Static
routing, blind replication and Spray each send once in their late run.
Scheduled routing reads both contacts, sees no timely route and sends
zero times. The schedule lets the source avoid work even though the
delivery count stays the same.

.. code-block:: sh

   for policy in Static Blind Spray Scheduled; do
       for suffix in "" Late; do
           c="Collection$policy$suffix"
           inet --release -u Cmdenv -c "$c" -r 0 || exit 1
           python3 summarize.py "results/$c-#0.sca" --horizon-seconds 45
       done
   done

Next, follow :doc:`two observations sharing a contact <../../scheduledobservation/doc/index>`.

The README explains the per-hop accounting.
:download:`README <../README.md>`
