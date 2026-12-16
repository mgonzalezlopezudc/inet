Maritime Gateways and Integration
=================================

A seabed measurement lives longer than any single packet that carries it. At a
surface buoy, an incoming acoustic UDP datagram—or a validated JANUS baseline
frame—can be transformed into a shore Ethernet datagram, a VDE-TER or VDE-SAT
radio request, or a DTN bundle stored for a future contact. Across every
protocol translation, two fields preserve continuity: the observation's unique
identity ``(sourceId, sequence)`` and its original creation timestamp
:math:`t_{\text{gen}}`.

.. figure:: ../scheduledobservation/doc/figures/route.svg
   :width: 100%
   :alt: Two acoustic hops feed a surface gateway and two scheduled links.

   End-to-end architecture of a multi-hop coastal observatory. At the
   underwater relay, ask whether the packet can advance upward; at the surface
   gateway, ask when and over which bearer to submit it; at shore, ask how old
   the displayed reading has become.

Start with a continuously connected buoy
----------------------------------------

Begin with five focused studies that keep the surface link available while
varying the underwater channel, gateway buffering, and surface bearer:

.. toctree::
   :maxdepth: 1

   ../maritimegateway/doc/index
   ../maritimegatewayimport/doc/index
   ../maritimegatewayjanus/doc/index
   ../maritimegatewayvde/doc/index
   ../maritimegateway/freshness/doc/index

Remove continuous connectivity and rank competing bearers
---------------------------------------------------------

Next, introduce intermittent contacts and competing multi-bearer links:

.. toctree::
   :maxdepth: 1

   ../scheduledobservation/doc/index
   ../maritimegatewayvde/adaptive/doc/index

These final two studies address complementary architectural questions. Use
**scheduled delivery** (:doc:`../scheduledobservation/doc/index`) when future
contact windows are known in advance and storage bridges the gaps between them.
Use the **adaptive multi-bearer gateway**
(:doc:`../maritimegatewayvde/adaptive/doc/index`) when UDP, VDE-TER, and
VDE-SAT compete for the same queued observations—and see how out-of-order
deliveries emerge when configured delay estimates diverge from live service
latencies.
