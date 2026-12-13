Transferring Bundles Across Intermittent TCP Connections
========================================================

A buoy holds one reading until a vessel comes into range. Once TCP connects,
how many things must succeed before the vessel can use it? Start with a
single bundle. Change the size of the pieces the receiver accepts, shorten
the time available and finally divide one application record into several
bundles.

.. figure:: tcpcl.svg
   :width: 100%
   :alt: One 59-byte bundle can cross a session in a single segment or in four segments of 19, 19, 19 and 2 bytes. A separate example fragments five application bytes into three bundles.

   The top two rows count encoded bundle bytes in TCPCL segments.
   The last row counts application bytes before bundle headers are added.

Follow four boundaries
----------------------

A Bundle Protocol agent retains an application data unit while waiting for a
suitable contact. It can submit an encoded bundle to a convergence layer
that knows how to use a particular transport. Here the TCP convergence
layer, version 4 (TCPCLv4), establishes a session with its peer over a TCP
connection.

TCP supplies an ordered byte stream. One read may contain part of a segment
or bytes from several messages. TCPCL supplies framing and transfer
acknowledgments. The receiving bundle agent still has to accept the bundle.
If the record arrived as several bundle fragments, the application must wait
for reassembly.

Run the session cases
---------------------

From the checkout root, load the OMNeT++ and INET environments and use a
release build with ``BundleProtocolResearch`` and ``BundleTcpcl``. The
following command extracts the native session fixture into a fresh temporary
directory, builds its example endpoints and checks the expected scalar
results. The directory printed at startup contains the generated network,
configuration and scalar files.

.. code-block:: sh

   sh showcases/dtncollection/run_contacts.sh tcpcl

The experiment uses ``tests/protocol/dtn/BundleTcpSession.test``. The
numbered cases are interventions, not independent samples. Start by
comparing ``case-0.sca`` and ``case-1.sca``. Both deliver one bundle and
acknowledge one transfer.

Separate segmentation from refusal
----------------------------------

The first receiver permits a 59-byte segment. The second permits 19 bytes.
Three full segments carry 57 bytes, leaving two for the fourth. In case 1
the receiver records ``receivedSegments 4``. Its socket reads only seven
bytes at a time. A seven-byte read limit has no reason to divide the 19-byte
segments evenly.

Case 5 limits the **entire transfer** to 58 bytes. The sender records zero
sent segments. Cutting each segment into smaller pieces cannot make a
59-byte bundle fit that limit. In case 2 the receiver instead has only one
byte of storage. The sender records a rejected transfer and no
acknowledgment.

Put a clock on the transfer
---------------------------

Connection setup starts after a 2 s delay. In case 6 the original bundle has
only 100 ms of lifetime. The agent expires it before sending any segment. In
case 4 a 1 ms session timeout causes a failure with no delivery. These two
empty destinations have different explanations.

Cases 7 and 9 keep the same keepalive settings and increase the link delay
from 600 to 1,200 ms. Case 7 acknowledges the transfer. Case 9 records an
idle timeout at the receiver and no delivery. A quiet connection can be
indistinguishable from a slow one to a timer. These cases exercise session
failure without assuming automatic resumption of a partial transfer.

Count the delivered records
---------------------------

Cases 14 and 15 split a five-byte application record into pieces of two, two
and one byte. Each travels as a separate bundle. With five bytes of
reassembly capacity, three transfers are acknowledged and one record is
reassembled. With four bytes, the receiver cannot accommodate the declared
record. All three are rejected.

Follow :doc:`../../protection/doc/index` to see why even a one-byte
difference can also matter at an intermediate relay.
