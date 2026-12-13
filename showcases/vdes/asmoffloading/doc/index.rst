Offloading Application Data from AIS to ASM
===========================================

Twelve vessels each broadcast the same six-byte payload near the same
time. Run 0 puts the payload on the AIS channels in Message 8. Run 1
uses the dedicated ASM channels in Message 2. Vessel position
reporting, station locations, message submission times and seed stay
the same. One shore application listens for each format.

.. figure:: exchange.svg
   :width: 100%
   :alt: Fleet of 12 to Shore, AIS Message 8. Fleet of 12 to Shore, ASM Message 2.

   Two alternative ways to send the same six bytes. The counts include each
   sender once at shore.

Which resource does offloading free?
------------------------------------

An application-specific message (ASM) carries data beyond the routine
position reports. Sending it through the Automatic Identification
System (AIS) puts both kinds of traffic in the same pool of channel
time. Moving the application traffic to dedicated frequencies removes
that particular source of overlap from the AIS pool.

There are still two ways to contend. Different vessels may choose
overlapping opportunities at the shore receiver. On a single vessel,
services can also need the same radio equipment at the same time.
A separate channel helps with the first problem while local scheduling
still has to handle the second. Watch the equipment coordinator before
looking for a burst at shore.

Use the payload as the common unit. Twelve distinct senders offering
six bytes each give a ceiling of 72 useful bytes. A rise of 12 bytes
means two additional senders reached shore. It says little about
airtime efficiency because the two frame formats can spend different
numbers of bits carrying those six bytes.

Putting the same request into two services
------------------------------------------

In a busy port a small application message competes with the
position information that other vessels depend on. One possibility
is to encode the data as a binary broadcast on the Automatic
Identification System (AIS). Another is to use the application-
specific messaging service in the VHF Data Exchange System (VDES).
The experiment asks how many different vessels can be heard at one
shore station during a short burst of demand.

Open ``VdesCoastalShowcase.ned`` in ``showcases/vdes``. It inherits
the harbor network with a vector of vessels and a base station.
The two rows of ships in the canvas make their indices easy to
read. The actual radio positions come from the stationary mobility
settings. There is no movement between runs and no change of
receiver location.

.. literalinclude:: ../../omnetpp.ini
   :language: ini
   :lines: 36-45

Both applications exist on every vessel. The ``offload`` iteration
variable makes exactly one of them submit the six ASCII bytes
``HARBOR``. The other receives a negative send time and remains
inactive. The first request occurs at 132 s and the last at
132 + 11 × 0.025 = 132.275 s. This narrow interval creates
competition while keeping the sender order the same.

Do the first and last vessels finish in that order?
----------------------------------------------------

The send time says when the application hands a request to the
service. Channel access still has to find a suitable transmission
opportunity. A vessel submitting later can therefore appear first
on the shore trace. In run 0 the first decoded Message 8 comes
from 244001004 at about 132.2043 s. In run 1 the first decoded
ASM Message 2 comes from 244001006 at about 132.1858 s.

Use the shore application log to reconstruct the cumulative curve.
Keep one row per Maritime Mobile Service Identity (MMSI) with the
expected payload ``484152424f52`` in hexadecimal. Discard receptions
at other vessels. The same broadcast can be decoded in several
places and a raw count of all matching lines can exceed twelve.

The missing MMSIs in the AIS run are 244001005 and 244001006.
Both appear in the ASM run. Use them as starting points for an
investigation of access and reception. A missing application line
by itself cannot establish whether a request was deferred or a
transmitted burst was lost. This one seed demonstrates an outcome
under the selected timing. Estimating an improvement for other
traffic patterns would require repeated, paired workloads.

Run the showcase
----------------

From ``showcases/vdes``, run both configurations with the INET
environment loaded. Use Qtenv to inspect either run interactively.

.. code-block:: sh

   inet --debug -u Cmdenv -c AsmOffloading -r 0
   inet --debug -u Cmdenv -c AsmOffloading -r 1

.. figure:: qtenv.webp
   :alt: Qtenv shows the twelve coastal vessels and the shore receiver in the ASM run.

   The ``AsmOffloading`` run 1 setup in Qtenv.

Results
-------

The twelve applications submit their payloads from 132.000 to 132.275 s.
The table counts distinct sender MMSIs in the shore application's
receive log over the 190 s run.

.. list-table::
   :header-rows: 1

   * - Service
     - Payloads received at shore
     - Application bytes received
   * - AIS Message 8
     - 10 of 12
     - 60
   * - ASM Message 2
     - 12 of 12
     - 72

These are results for seed set 1. In the ASM run the shared equipment
coordinator still checks local AIS commitments before admitting ASM RF.
To distinguish a completed send from shore delivery, compare a vessel's
request outcome with the shore's ``Received Message 8`` or
``Received ASM Message 2`` line for the same MMSI.

.. figure:: delivery-over-time.png
   :alt: Cumulative delivery steps reach ten payloads for AIS and twelve for ASM.

   Cumulative first receipt of the six-byte payload from each MMSI.
   The plot shows 132–134 s, which contains all shore receipts in both runs.
   See :ref:`vdes-showcase-figures` for the plot commands.
