Underwater Networking
=====================

In underwater acoustic networks, a hydrophone can listen to completely silent
water even while an interfering packet is already racing toward it. Place two
seabed sensors 150 m on opposite sides of a surface buoy (300 m apart). At
:math:`1{,}500\text{ m/s}`, each packet spends 100 ms traveling to the buoy—and
a full **200 ms** crossing the gap between the two sensors. During those first
200 ms, carrier sensing tells the second sensor nothing about the first
sensor's transmission.

.. figure:: scheduling/doc/scheduling.svg
   :width: 100%
   :alt: Two senders wait for a common slot or transmit in separate assigned slots.

   Contrasting shared contention slots (Slotted ALOHA) with dedicated assigned
   slots (Static TDMA). Depending on slot alignment and guard times,
   synchronization can align colliding arrivals just as easily as it can
   separate them.

.. toctree::
   :maxdepth: 1

   ../acousticnetwork/doc/index
   scheduling/doc/index
   ../acousticfama/doc/index
   ../underwaterrouting/doc/index
   ../underwaterranging/doc/index

How these five studies fit together
-----------------------------------

The first three showcases examine **medium access**—who gets to speak on the
shared acoustic channel and at what latency and energy cost (CSMA, Slotted
ALOHA, Static TDMA, Slotted FAMA, and out-of-band tone access). The final two
examine **multi-hop forwarding and localization**—deciding which relays should
advance a packet upward and showing why even a perfectly scheduled Depth-Based
Routing (DBR) relay stalls if its live acoustic depth fix expires.

Once packets reliably reach the surface buoy, continue to
:doc:`../maritime/gateways` to carry them across the air–water boundary to
shore.
