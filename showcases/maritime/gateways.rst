Maritime Gateways and Integration
=================================

An observation has a longer life than any one of the packets that
carries it. At a buoy, a received frame can become a new datagram,
a request to a vessel radio or a bundle held for the next contact.
Follow the observation identity and its creation time across that
change of format.

.. figure:: ../scheduledobservation/doc/figures/route.svg
   :width: 100%
   :alt: Two acoustic hops feed a surface gateway and two scheduled links.

   At the underwater relay ask whether the packet can advance. At
   the surface gateway ask when the next link can carry it. At shore
   ask how old the measurement has become.

Start with a connected buoy
---------------------------

.. toctree::
   :maxdepth: 1

   ../maritimegateway/doc/index
   ../maritimegatewayimport/doc/index
   ../maritimegatewayjanus/doc/index
   ../maritimegatewayvde/doc/index
   ../maritimegateway/freshness/doc/index

Then remove continuous connectivity
-----------------------------------

.. toctree::
   :maxdepth: 1

   ../scheduledobservation/doc/index
   ../maritimegatewayvde/adaptive/doc/index

The final two experiments answer different design questions. Use
scheduled delivery when the next contact is known in advance. Use
the adaptive gateway to see what happens when several services
compete for the same observation and their delay estimates disagree
with the actual arrival times.
