Protecting Data Across Maritime Relays
======================================

A vessel collects a bundle from a sensor and carries it to shore. The vessel
must update the number of hops traveled. The shore station wants to verify
that the measurement still matches what the source sent. Can both
requirements hold when the vessel has no key for the measurement?

.. figure:: protection.svg
   :width: 100%
   :alt: A 207-byte protected bundle reaches a relay. Incrementing the hop count from 23 to 24 makes the forwarded bundle 208 bytes. Shore verifies the original protected blocks.

   The UDP waypoint experiment protects the primary block and payload.
   The mutable Hop Count block travels alongside them. The relay has no verification key.

Decide what travels through storage
-----------------------------------

A transport security session ends at the peer. On a two-leg journey the
relay terminates one connection and initiates another. A protection block
inside a bundle can remain with the record during storage and transfer
across multiple links.

This study uses Bundle Protocol Security (BPSec). A Block Integrity Block
(BIB) carries verification results for selected parts of the bundle. The
primary block identifies the bundle and its lifetime. The payload holds the
application data. In this example the destination verifies both. The relay
can retain and forward their original wire representation while changing the
separate Hop Count block.

Integrity alone leaves the contents readable. A Block Confidentiality Block
(BCB) serves a different purpose. Keep that distinction in mind when
inspecting the separate confidentiality example below.

Predict the size at the second contact
--------------------------------------

The scripted source sends a 207-byte bundle at 1.2 s. The next contact opens
at 1.5 s. The initial Hop Count is 23. In the compact integer encoding used
here, 23 fits directly into one byte. The value 24 requires an extra byte.
The forwarded image therefore occupies 208 bytes even though the application
still contains a single byte.

From the INET root, use a release build with bundle support, OMNeT++ build
tools and OpenSSL development files. The helper builds the native waypoint
fixture in a temporary directory. If the INET Makefile omits the optional
provider, the helper compiles it into the fixture.

.. code-block:: sh

   sh showcases/dtncollection/run_contacts.sh waypoint
   python3 doc/project/evidence/protocol/bpv7/verify_bpsec_waypoint.py --openssl

The first command checks nine simulation cases. The second independently
checks the encoded examples. Look in the printed directory for
``case-0.sca``. One authenticated application delivery completes the
journey.

Locate the first point of failure
---------------------------------

**Case 1.** The relay can receive 207 bytes, but its submission limit is
also 207 bytes. Look for ``refusedSize 1`` at the outgoing convergence
layer. The extra byte matters before any transmission on that link.

**Case 7.** A residence limit of 100 ms expires before the contact at 1.5 s.
Look for one accepted record and 207 expired bytes at the relay. The
outgoing size limit is irrelevant in this case.

**Case 6.** The receiving agent does not accept the waypoint Hop Count
profile. The relay forwards the record and the destination refuses it.
Seeing a transmission at the relay cannot establish delivery at shore.

Compare the scope of protection
-------------------------------

The following independent examples use public test data. The first requires
Python's ``cryptography`` package. The second requires a release build with
``BundleTcpclTls`` enabled and exercises mutually authenticated TLS 1.3
between TCPCL peers.

.. code-block:: sh

   python3 doc/project/evidence/protocol/bpv7/verify_bpsec_contexts.py --aes
   python3 doc/project/evidence/model/dtn/verify_tcpcl_tls.py --mode release

The first check reproduces integrity and authenticated encryption examples.
The second checks peer agreement for one connection. Neither changes the UDP
experiment above. Sketch two adjacent TLS connections with an interval of
storage between them. Which information can the final station verify about
the original source using only its own connection to the relay?
