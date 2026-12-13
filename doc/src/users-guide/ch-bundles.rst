.. _ug:cha:bundles:

Delay-tolerant bundle delivery
==============================

A sensor can reach a vessel at 5 s. The vessel can reach shore at 25 s. An IP
route requiring both links to be available at once cannot use this sequence.
A bundle agent can accept an application record, store it and pass it to the
next peer when a contact opens. Each hop uses a separate transport exchange.

.. figure:: maritime/contacts.svg
   :width: 100%
   :alt: A bundle created at 1 s crosses at 5 and 25 s. A 15 s lifetime ends before the second contact.

   Storage at the relay joins two disjoint windows. The lifetime starts
   at the source. A new UDP datagram at the relay does not renew it.

Create a store-and-forward path
-------------------------------

Enable ``BundleProtocolResearch`` and ``DtnCollectionShowcase``. In
``showcases/dtncollection`` run ``Delivered`` and ``Expired``. Both use a
sensor, relay and receiver. IP forwarding at the relay is disabled. Compare
the bundle agent's deliveries, expired records and retained bytes at each
node.

.. code-block:: ini

   *.sensor.app[0].peers = "relay%ppp0 9020 93"
   *.sensor.app[0].routes = "dtn://sink/app 0"
   *.sensor.app[0].contacts = "0 5 10"

The destination endpoint ID names the final service. The route selects peer
index 0. That peer uses the relay's first PPP address, UDP port 9020 and a
93-byte IP budget. The contact permits submission to this peer between 5 and
10 s. In the example a 59-byte bundle plus 28 bytes of UDP and IPv4 headers
fits. Account for PPP overhead separately when computing wire time.

The ``Expired`` configuration gives a record created at 1 s a lifetime of
15,000 ms. At 16 s its age equals its lifetime. The first expired millisecond
is 16.001 s. The 25 s window is too late. One record can expire in more than
one store. Count distinct application identities at the receiver to measure
delivery.

Choose a forwarding policy
--------------------------

Begin with ``CollectionStatic`` to select next hops explicitly. Use
``CollectionBlind`` when the comparison calls for replication at each
outgoing opportunity. ``CollectionSpray`` transfers a bounded number of
replication credits. Its four credits and two attempts constrain network load
without predicting when a copy will reach shore. Compare these with
``CollectionScheduled`` and then repeat with the ``Late`` suffix.

Inspect the source's submitted bytes even when no records arrive. A plan that
rules out the second contact can save the first transmission. The local agent
cannot reserve capacity on another node. The same contact may look attractive
to several senders.

Scheduled bundle forwarding
---------------------------

The :ned:`BundleUdpCla` module can choose its next hop from a directed
contact plan. Keep the existing IPv4 peer triples and give each peer one
canonical node ID, in the same order. The sensor in the
``CollectionScheduled`` configuration uses the following settings::

    *.sensor.app[0].peers = "relay%ppp0 9020 256"
    **.app[0].routes = ""
    **.app[0].contacts = ""
    **.app[0].cla.scheduledRouting = true
    **.app[0].cla.contactPlanFile = "contacts.csv"
    *.sensor.app[0].cla.scheduledPeerNodes = "dtn://relay/"

Each node needs its own ordered peer mapping. Use the same plan file at
each node, relative to the run directory.
The first two rows in ``showcases/dtncollection/contacts.csv`` are::

    contact_id,from_node,to_node,open_s,close_s,rate_bps,owlt_s
    collect,dtn://sensor/,dtn://relay/,5,10,1000000,0.001

Use unique contact IDs and nonoverlapping transmission windows per sender.
Times are exact simulation seconds. The logical service interval includes
the bundle and 28 bytes of UDP and IPv4 headers. A transfer may finish at
window close, but predicted arrival must precede expiry. The next node
recomputes its route when it receives the bundle. Each agent attempts only
one local handoff per retained identity, even after downstream loss.

Use accurate clocks and unprotected, unfragmented bundles without mutable
forwarding extensions. Keep TCPCL, replication, static deletion and
residence limits disabled. These restrictions apply to scheduled routing.

Bound storage and observe failures
----------------------------------

:ned:`BundleProtocolAgent` limits the number of records and the total stored
bytes independently. A large number of small bundles can exhaust
``maxRecords`` before ``maxStoredBytes``. Retained duplicate history has its
own ``maxTombstones`` limit. A local residence cap limits time spent at a
particular agent. It does not rewrite the bundle lifetime seen by a
downstream peer.

For static UDP forwarding, ``deleteOnNoKnownRoute`` and
``deleteOnNoTimelyContact`` distinguish a missing next hop from a missing
opportunity to use one. The optional reception, forwarding, delivery and
deletion reports describe different events. Enable the corresponding report
capability and request the relevant reports at the producer. A generated
report still needs a route home.

When fragmenting a record, budget separately for each encoded bundle and for
the original application data unit at the receiver. ``fragmentPayloadBytes``
controls local fragmentation. ``maxReassemblyBytes`` must accommodate the
object being reconstructed. Forwarding fragments, refragmentation, Hop Count
and Previous Node handling are separate options with profile-specific
restrictions. Begin with a working whole-bundle configuration and change one
option at a time.

Transfer over TCP
-----------------

With ``BundleTcpcl`` enabled, :ned:`BundleTcpCla` exchanges bundles over TCP
using TCPCLv4. The peer's segment limit controls how much of a transfer fits
in one segment. Its transfer limit controls whether the entire bundle is
acceptable. For 59 encoded bytes a 19-byte segment limit needs four segments.
A 58-byte transfer limit prevents the transfer from starting.

From the INET root, run ``sh showcases/dtncollection/run_contacts.sh tcpcl``
with the OMNeT++ build tools and a release library. Compare the printed
temporary directory's cases 0 and 1 for segmentation, 5 for refusal and 14
and 15 for reassembly. The :docs:`TCPCL walkthrough
<showcases/dtncollection/tcpcl/doc/index.html>` explains the session timeout
and keepalive controls.

Select the scope of protection
------------------------------

``BundleTcpclTls`` enables a mutually authenticated TLS session between TCPCL
peers. A relay terminates one session and establishes another.
``BundleSecurity`` provides configured protection for bundle content. A Block
Integrity Block authenticates selected blocks. A Block Confidentiality Block
can also hide payload contents. The sender and destination must agree on the
profile.

For the bounded UDP waypoint example run ``sh
showcases/dtncollection/run_contacts.sh waypoint``. The relay can advance the
Hop Count while leaving the protected primary block and payload intact.
Changing 23 to 24 needs one extra encoded byte. The outgoing size limit can
therefore reject a bundle that fit on ingress. Compare the :docs:`waypoint
cases <showcases/dtncollection/protection/doc/index.html>` before combining
features. A successful session alone cannot establish end-to-end application
delivery.
