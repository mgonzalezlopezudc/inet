Delay-Tolerant Networking
=========================

A buoy has a reading now, a passing vessel can collect it in five
seconds and the vessel will reach shore much later. No single instant
connects all three nodes. A bundle agent can bridge the gap by keeping
a record between contacts. What has to survive at each stop?

.. figure:: ../dtncollection/doc/media/contact-windows.svg
   :width: 100%
   :alt: Two disjoint contacts connected by storage at a relay.

   The clock starts when the source creates the bundle. Moving it
   into a relay's store leaves less time for the second crossing.

.. toctree::
   :maxdepth: 1

   ../dtncollection/doc/index
   ../dtncollection/tcpcl/doc/index
   ../dtncollection/protection/doc/index

The first study chooses a route through time. The second follows
the bytes across one connection. The third follows protected content
across a relay that has to change part of the bundle. Keep three
questions separate throughout. Did the relay accept the bundle?
Did the next transfer finish? Could the destination deliver the
original record?

Continue with :doc:`../scheduledobservation/doc/index` to trace a
record from an underwater source through the surface gateway.
