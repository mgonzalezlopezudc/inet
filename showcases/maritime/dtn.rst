Delay-Tolerant Networking
=========================

Suppose a moored buoy holds a fresh sensor reading right now, a passing survey
vessel will enter radio range five seconds from now, and that vessel will not
reach shore until twenty-five seconds later. No single instant in time connects
all three nodes simultaneously, so standard IP routing has no end-to-end path
to forward along. A **Bundle Protocol (BPv7)** agent bridges temporal
partitions by storing each application record between contacts and forwarding
it over a fresh transport hop whenever the next link opens.

.. figure:: ../dtncollection/doc/figures/contact-windows.svg
   :width: 100%
   :alt: Two disjoint contacts connected by storage at a relay.

   Store-carry-forward delivery across two disjoint contact windows. A bundle's
   lifetime starts counting at the *source* upon creation, so every second
   spent waiting in a relay's store leaves less margin for the remaining hops.

.. toctree::
   :maxdepth: 1

   ../dtncollection/doc/index
   ../dtncollection/tcpcl/doc/index
   ../dtncollection/protection/doc/index

How to read these three studies
-------------------------------

Together, the three DTN showcases trace a bundle from routing in time down to
wire framing and cryptographic protection:

1. **Routing across time** (:doc:`../dtncollection/doc/index`) compares static
   next hops, blind replication, bounded Spray-and-Wait, and scheduled
   contact-plan routing when a downstream contact arrives on time or too late.
2. **Convergence over TCP** (:doc:`../dtncollection/tcpcl/doc/index`) zooms into
   a single TCPCLv4 link to follow segment limits, transfer refusal,
   reassembly, and session keepalives.
3. **Protection across relays** (:doc:`../dtncollection/protection/doc/index`)
   contrasts hop-by-hop mutual TLS with end-to-end BPSec integrity and
   confidentiality while a relay mutates the Hop Count extension block.

Keep three diagnostic questions strictly separate across every run: *Did the
relay accept the bundle into storage? Did the outgoing convergence transfer
finish? And did the final destination deliver the original application record?*

When you are ready to feed real underwater observations into a scheduled DTN
contact plan, continue with :doc:`../scheduledobservation/doc/index`.
