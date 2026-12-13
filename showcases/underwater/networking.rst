Underwater Networking
=====================

A hydrophone can be listening to a quiet channel even as a packet
travels toward it. Put two sensors on opposite sides of a buoy.
At 150 m from the buoy and 1,500 m/s, each packet spends 100 ms
in transit. The sensors are twice as far apart. What can one
sensor learn about the other's transmission in the first 200 ms?

.. figure:: scheduling/doc/scheduling.svg
   :width: 100%
   :alt: Two senders wait for a common slot or transmit in separate assigned slots.

   Follow the first two reports. Scheduling can bring separate
   arrivals together as easily as it can keep them apart.

.. toctree::
   :maxdepth: 1

   ../acousticnetwork/doc/index
   scheduling/doc/index
   ../acousticfama/doc/index
   ../underwaterrouting/doc/index
   ../underwaterranging/doc/index

The first three studies ask who gets the channel. The next two ask
who should forward the packet. Even a perfectly scheduled relay
may be unable to decide whether it is closer to the surface if
its last depth estimate has expired.

Continue to :doc:`../maritime/gateways` to follow the measurement
through a change of medium.
