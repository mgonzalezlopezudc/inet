.. _ug:cha:bundles:

Delay-tolerant bundle delivery
==============================

Imagine a seabed mooring that can upload readings to a passing survey vessel at
:math:`t = 5\text{ s}`, while the vessel will not enter coastal radio range
until :math:`t = 25\text{ s}`. At no single moment in time does a complete
end-to-end path exist between sensor and shore. Conventional IP routing—which
assumes contemporaneous end-to-end connectivity and drops packets when no
next-hop link is up—cannot bridge this gap.

**Delay-Tolerant Networking (DTN)** and the **Bundle Protocol Version 7 (BPv7,
RFC 9171)** use **store-carry-forward** delivery. Each bundle carries a
destination endpoint ID (EID), a creation timestamp and a lifetime.
``BundleProtocolAgent`` retains admitted data in ``BundleStore`` while waiting
for a suitable contact. A bundle can expire before that contact opens.
``BundleUdpCla`` schedules a UDP submission. Local submission alone cannot
confirm that the next agent received the bundle or that the destination
accepted its contents.

.. figure:: maritime/contacts.svg
   :width: 100%
   :alt: A bundle created at 1 s crosses at 5 and 25 s. A 15 s lifetime ends before the second contact.

   Store-carry-forward delivery across two disjoint contact windows. Crucially,
   a bundle's lifetime clock starts ticking at the *source* upon creation—a new
   UDP or TCP transfer at the relay never resets its expiry deadline.

Create a store-and-forward path
-------------------------------

Enable ``BundleProtocolResearch`` and ``DtnCollectionShowcase``, then run
``Delivered`` and ``Expired`` in ``showcases/dtncollection``. Both scenarios
connect a sensor, a relay, and a shore sink over wired PPP links with **IPv4
forwarding deliberately disabled at the relay**—so the only way data can reach
shore is through the Bundle Protocol agents. Compare the agents' delivered
counts, expired records, and retained storage bytes at each node.

.. code-block:: ini

   *.sensor.app[0].peers = "relay%ppp0 9020 93"
   *.sensor.app[0].routes = "dtn://sink/app 0"
   *.sensor.app[0].contacts = "0 5 10"

Each line plays a distinct architectural role:

* ``routes`` maps the final application destination EID (``dtn://sink/app``) to
  local peer index ``0``.
* ``peers`` binds peer index ``0`` to a concrete convergence-layer endpoint:
  the relay's ``ppp0`` address, UDP port ``9020``, and a 93-byte IPv4 payload
  budget.
* ``contacts`` opens a transmission window to peer ``0`` from ``5 s`` to
  ``10 s``.

In this scenario, a 59-byte encoded bundle plus 28 bytes of UDP (8 B) and IPv4
(20 B) headers totals 87 bytes, fitting cleanly within the 93-byte IP budget
(remember to add PPP framing overhead separately when computing wire
serialization time).

In ``Expired``, the source creates a bundle at ``1.000 s`` with a lifetime of
``15,000 ms``. Because age is checked in whole milliseconds, the bundle's age
equals its lifetime at ``16.000 s`` and it first expires at ``16.001 s``—well
before the relay's second contact opens at ``25 s``. Notice that if both the
source and the relay retain copies, the *same* logical bundle can expire in
multiple stores; always count distinct application identities at the sink when
measuring delivery ratio.

.. figure:: maritime/qtenv-dtncollection.png
   :width: 72%
   :alt: Qtenv canvas of the dtncollection showcase showing sensor, relay, and sink connected across contact-gated links.

   ``Delivered`` in ``showcases/dtncollection`` opened in Qtenv. Although the
   physical PPP links stay attached throughout the run, the bundle agents only
   submit datagrams during configured contact windows.

Choose a forwarding policy
--------------------------

How should a bundle agent decide whether to spend a scarce contact window?
``showcases/dtncollection`` compares four classic DTN forwarding policies on
identical workloads—first when the second contact arrives on time, and then
with the ``Late`` suffix when the second contact opens *after* bundle expiry:

* **Static forwarding (``CollectionStatic``):** Follows a fixed next-hop table
  without checking whether downstream contacts will open before expiry.
* **Blind / Epidemic replication (``CollectionBlind``):** Replicates bundles
  onto every available outgoing contact, maximizing delivery chances in
  unpredictable networks at the cost of heavy channel and buffer overhead.
* **Spray-and-Wait (``CollectionSpray``):** Attaches a finite replication
  budget (here four credits and two attempts), bounding network load without
  needing a schedule of future contacts.
* **Scheduled / Contact-Plan forwarding (``CollectionScheduled``):** Evaluates
  a directed graph of known future contacts (in the spirit of Contact Graph
  Routing) and checks whether an end-to-end path can deliver the bundle
  *before* its expiry timestamp.

When comparing policies, inspect **source submitted bytes** even in runs where
zero bundles reach shore: in ``CollectionScheduledLate``, the source sees from
the contact plan that the relay's late contact misses the deadline and avoids
wasting the first transmission altogether! Keep in mind that each agent plans
locally and cannot reserve capacity on another node, so multiple senders can
still contend for the same attractive contact.

Scheduled bundle forwarding with a contact plan
-----------------------------------------------

To enable scheduled routing on :ned:`BundleUdpCla`, keep your IPv4 ``peers``
triples, clear static ``routes`` and ``contacts``, and map each peer index in
the same order to a canonical DTN node ID via ``scheduledPeerNodes``:

.. code-block:: ini

   *.sensor.app[0].peers = "relay%ppp0 9020 256"
   **.app[0].routes = ""
   **.app[0].contacts = ""
   **.app[0].cla.scheduledRouting = true
   **.app[0].cla.contactPlanFile = "contacts.csv"
   *.sensor.app[0].cla.scheduledPeerNodes = "dtn://relay/"

Every node uses its own ordered ``scheduledPeerNodes`` mapping while reading
the same contact-plan CSV relative to the run directory. The first two rows of
``showcases/dtncollection/contacts.csv`` look like:

.. code-block:: text

   contact_id,from_node,to_node,open_s,close_s,rate_bps,owlt_s
   collect,dtn://sensor/,dtn://relay/,5,10,1000000,0.001

Follow these modeling rules when authoring contact plans:

* Give every row a unique ``contact_id`` and ensure transmission windows from
  the same sender do not overlap.
* Express ``open_s``, ``close_s``, and one-way light/sound time ``owlt_s`` in
  exact simulation seconds.
* The scheduler budgets logical service time over the encoded bundle plus 28
  bytes of UDP/IPv4 headers. A transfer may finish right at ``close_s``, but
  predicted arrival at the destination must strictly precede bundle expiry.
* Each downstream agent recomputes its route upon receipt, and attempts at most
  one local handoff per retained bundle identity (even after downstream loss).
* Scheduled routing currently requires synchronized clocks and unprotected,
  unfragmented bundles without mutable forwarding extensions, with TCPCL,
  replication, static deletion, and residence limits disabled.

Bound storage, fragmentation, and status reports
------------------------------------------------

:ned:`BundleProtocolAgent` enforces storage caps along two independent axes:
``maxRecords`` (bundle count) and ``maxStoredBytes`` (total memory). A burst of
tiny sensor readings can exhaust ``maxRecords`` long before filling
``maxStoredBytes``. Duplicate-suppression history is bounded separately by
``maxTombstones``. A local **residence limit** caps how long a bundle may sit
at a specific relay without altering the global bundle lifetime seen
downstream.

For static UDP forwarding, ``deleteOnNoKnownRoute`` and
``deleteOnNoTimelyContact`` let you distinguish a missing next hop from a
contact that opens too late. Optional BPv7 **status reports** (reception,
forwarding, delivery, and deletion) must be both enabled as agent capabilities
and requested by the bundle producer—and remember that a generated status
report is itself a bundle that requires a return route home.

When links have small MTUs, enable **bundle fragmentation** via
``fragmentPayloadBytes`` at the sender and size ``maxReassemblyBytes`` at the
destination to hold the full original application data unit (ADU). Always
budget separately for each encoded fragment on the wire and the reassembled ADU
at the receiver. Fragment forwarding, refragmentation, Hop Count, and Previous
Node blocks carry profile-specific options—start from a verified whole-bundle
setup and toggle one feature at a time.

Reliable convergence over TCP (TCPCLv4)
---------------------------------------

When an intermittent maritime link supports TCP (for example, a vessel docking
at a pier or a high-rate surface backhaul), enable ``BundleTcpcl`` to exchange
bundles via :ned:`BundleTcpCla` using **TCPCLv4 (RFC 9174)**. Two negotiated
limits govern every session:

* **Segment MRU (segment limit):** Maximum bytes carried in a single TCPCL
  ``XFER_SEGMENT`` message. A 59-byte bundle crossing a 19-byte segment limit
  splits into four segments (:math:`\lceil 59 / 19 \rceil = 4`).
* **Transfer MRU (transfer limit):** Maximum total bundle size a peer will
  accept. A 58-byte transfer limit causes the peer to refuse a 59-byte bundle
  before transfer even begins.

From the INET root (with OMNeT++ build tools and a release library), run
``sh showcases/dtncollection/run_contacts.sh tcpcl`` and inspect the printed
temporary directory: compare cases ``0`` and ``1`` for segmentation, case ``5``
for transfer refusal, and cases ``14`` and ``15`` for reassembly. See the
:docs:`TCPCL walkthrough <showcases/dtncollection/tcpcl/doc/index.html>` for
session idle timeouts and keepalive tuning.

Select the right scope of security: TLS vs. BPSec
-------------------------------------------------

In a multi-hop DTN, encrypting a link is *not* the same as protecting the
bundle end to end:

* **``BundleTcpclTls`` (hop-by-hop transport security):** Establishes a
  mutually authenticated TLS session between adjacent TCPCL peers. The relay
  terminates the incoming TLS session, stores the bundle locally, and opens a
  separate TLS session on the outgoing hop.
* **``BundleSecurity`` (end-to-end BPSec, RFC 9172):** Protects specific blocks
  inside the bundle itself across untrusted relays. A **Block Integrity Block
  (BIB)** cryptographically authenticates target blocks (such as the immutable
  primary block and payload), while a **Block Confidentiality Block (BCB)**
  encrypts payload bytes so intermediate relays cannot read them. Source and
  destination must share a compatible security profile.

.. figure:: maritime/dtn-security-boundaries.svg
   :width: 100%
   :alt: Architecture diagram contrasting hop-by-hop TCPCLv4+TLS sessions with end-to-end BPSec BIB/BCB protection while a relay updates the mutable Hop Count block.

   Hop-by-hop TLS versus end-to-end BPSec. While TLS secures each individual
   contact link, BPSec protects the primary and payload blocks across storage
   at intermediate relays—even as the relay legitimately mutates the Hop Count
   extension block.

Run ``sh showcases/dtncollection/run_contacts.sh waypoint`` to explore a subtle
real-world edge case in CBOR-encoded bundles: the relay validly increments the
mutable **Hop Count** block while leaving the BIB/BCB-protected primary and
payload blocks untouched—yet incrementing a CBOR integer from ``23`` to ``24``
adds **one extra encoded byte**, which can cause a tight outgoing size limit to
reject a bundle that fit on ingress!

.. tip:: How many bundles can a contact carry?

   For a single static UDP contact, the first eligible bundle can leave at
   opening. The closing instant is excluded. With a backlog ready at opening
   and no previous pacing restriction, the upper bound on submissions is
   :math:`\lceil (t_{\rm close}-t_{\rm open})/p \rceil`, where :math:`p`
   is the interval set by ``pacingSeconds``. At one-second spacing, a contact
   from 10 to 12 s allows submissions at 10 and 11 s. Extending it to
   12.1 s adds a third opportunity at 12 s.

   Check observation freshness separately. A record created at contact closure
   has already aged by the revisit gap when the next contact opens.
   ``MarineDtnObservationSink`` rejects it if its age at arrival reaches
   ``maxRecordAge``. Allow time for queueing and delivery as well as the gap.
   Bundle lifetime can also limit delivery. Explore both bounds in Section 4 of
   the :docs:`Interactive Maritime Physics Explorer <tutorials/maritime/doc/explorer.html>`.

Review the :docs:`waypoint protection
cases <showcases/dtncollection/protection/doc/index.html>` before combining
security and fragmentation features, and always remember that a successful
transport session alone does not prove end-to-end application delivery.
