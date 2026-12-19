Protecting Data Across Maritime Relays
======================================

Consider a vessel that collects a sensor bundle at sea and carries it to shore.
Along the way, the vessel must increment the bundle's Hop Count block to track
forwarding depth, while the shore station must cryptographically verify that
the measurement and its metadata remain exactly as the source created them. Can
both requirements hold simultaneously when the vessel holds no cryptographic
key for the measurement?

.. figure:: protection.svg
   :width: 100%
   :alt: A 207-byte protected bundle reaches a relay. Incrementing the hop count from 23 to 24 makes the forwarded bundle 208 bytes. Shore verifies the original protected blocks.

   The UDP waypoint experiment protects the primary block and payload with
   BPSec while leaving the mutable Hop Count block alongside them. The relay
   forwards the bundle without holding a verification key.

.. video:: protection-packets.mp4
   :width: 100%
   :align: center

   ``BundleWaypoint``, case 0. The relay increments the hop count from 23 to
   24. Watch the encoded bundle grow by one byte between the two
   transmissions.

Deciding What Travels Through Storage
-------------------------------------

Transport-layer security (such as TLS) protects bytes only between two adjacent
peers for the lifetime of a single connection. On a two-leg DTN journey, the
relay terminates the first transport session, buffers the bundle in storage,
and later opens an independent session to shore. Nothing in the second
transport session can prove that the relay—or an attacker with access to its
storage—left the original source's data intact.

Bundle Protocol Security (BPSec) solves this by binding cryptographic
protection directly to individual blocks inside the bundle so that security
context travels with the data across storage intervals and multiple hops:

* A **Block Integrity Block (BIB)** carries cryptographic verification results
  (such as an HMAC) over selected target blocks. Here, the primary block
  (which identifies the bundle and fixes its lifetime) and the payload block
  (which holds the application data) are integrity-protected so the destination
  can verify both. Because BPSec operates block-by-block, the relay can preserve
  their exact wire representations while freely updating the unprotected Hop
  Count extension block.
* A **Block Confidentiality Block (BCB)** provides authenticated encryption
  when payloads must also remain unreadable to intermediate relays. Whereas a
  BIB leaves protected blocks legible in transit and in storage, a BCB hides
  their plaintext—keep this distinction in mind when inspecting the separate
  confidentiality checks below.

Predicting the Size at the Second Contact
-----------------------------------------

At 1.2 s, the scripted source sends a 207-byte protected bundle whose initial
Hop Count is 23; the relay's next contact opens at 1.5 s. Bundle Protocol
version 7 encodes header fields in Concise Binary Object Representation
(CBOR), where unsigned integers use a variable-length encoding:

.. math::

   \text{len}_{\text{CBOR}}(n) =
   \begin{cases}
   1\text{ byte}, & 0 \le n \le 23 \\
   2\text{ bytes}, & 24 \le n \le 255
   \end{cases}

Values up to 23 fit directly into the 5-bit additional-information field of the
initial CBOR byte, whereas 24 requires a separate trailing argument byte.
Incrementing the Hop Count from :math:`23 \to 24` therefore expands the
serialized bundle by :math:`\Delta S = +1\text{ B}`, turning the 207-byte
incoming bundle into a 208-byte outgoing bundle even though the application
payload is still a single byte.

From the INET root, using a release build with bundle support, OMNeT++ build
tools, and OpenSSL development files, run the waypoint suite and independent
wire verifier. The helper builds the native waypoint fixture in a temporary
directory (compiling the optional crypto provider into the fixture if the INET
Makefile omits it):

.. code-block:: sh

   sh showcases/dtncollection/run_contacts.sh waypoint
   python3 doc/project/evidence/protocol/bpv7/verify_bpsec_waypoint.py --openssl

The first command executes nine simulation cases; the second independently
validates the encoded CBOR/BPSec structures. Inspect ``case-0.sca`` in the
printed output directory to confirm that one authenticated application delivery
completes the journey.

Locating the First Point of Failure
-----------------------------------

Because a bundle crosses admission, storage, outgoing framing, and final
verification boundaries in sequence, pinpointing *where* a run fails requires
reading the counters in order:

* **Case 1 (Outgoing MTU boundary).** The relay accepts the 207-byte incoming
  bundle, but its outgoing submission limit is also 207 bytes. After the
  :math:`23 \to 24` hop-count increment, the 208-byte bundle exceeds the limit
  before any frame hits the wire—look for ``refusedSize 1`` at the outgoing
  convergence layer.
* **Case 7 (Storage residence expiry).** A 100 ms residence limit expires well
  before the 1.5 s contact opens. The relay records one accepted bundle and
  207 expired bytes; the outgoing size limit is never even tested.
* **Case 6 (Policy rejection at destination).** The receiving agent rejects the
  waypoint Hop Count profile. The relay successfully forwards the 208-byte
  bundle, yet the destination refuses it—demonstrating that observing a
  transmission at the relay never guarantees acceptance at shore.

Comparing the Scope of Protection
---------------------------------

The following two standalone checks use public test data. The first requires
Python's ``cryptography`` package and reproduces BPSec integrity and
authenticated encryption (BIB/BCB) contexts. The second requires a release
build with ``BundleTcpclTls`` enabled and verifies mutually authenticated
TLS 1.3 between adjacent TCPCL peers:

.. code-block:: sh

   python3 doc/project/evidence/protocol/bpv7/verify_bpsec_contexts.py --aes
   python3 doc/project/evidence/model/dtn/verify_tcpcl_tls.py --mode release

Neither check alters the UDP waypoint experiment above, but comparing them
clarifies the architectural boundary. Sketch two adjacent TLS 1.3 connections
separated by a storage interval at a maritime relay: using only its own TLS
session with the relay, what can the shore station cryptographically prove
about the original sensor? Only that the *relay* authenticated the second leg—not
that the payload survived storage unmodified. End-to-end provenance requires
BPSec.
