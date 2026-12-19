Offloading Application Data from AIS to ASM
===========================================

In a busy port, routine vessel position reports on the Automatic Identification
System (AIS) share radio airtime with binary application messages. Under
ITU-R M.2092, the VHF Data Exchange System (VDES) relieves this congestion by
providing dedicated Application-Specific Message (ASM) channels. In this
showcase, twelve coastal vessels each broadcast the same six-byte payload within
a tight time window: run 0 sends the payload on the 25 kHz AIS channels using
Message 8, while run 1 offloads the same traffic to the dedicated 16 kHz ASM
channels using Message 2. Vessel position reporting, station locations, message
submission times, and the random seed remain identical across both runs, while a
single shore application listens for each format.

.. figure:: exchange.svg
   :width: 100%
   :alt: Fleet of 12 to Shore, AIS Message 8. Fleet of 12 to Shore, ASM Message 2.

   Two alternative ways to send the same six bytes. The counts include each
   sender once at shore.

.. video:: asmoffloading-packets.mp4
   :width: 100%
   :align: center

   ``AsmOffloading``, run 1. Three of the twelve ships send the harbor message
   on ASM. Each broadcast occupies one slot.

Which resource does offloading free?
------------------------------------

An application-specific message carries operational data beyond routine position
and navigation broadcasts. Transmitting those binary payloads through AIS
Message 8 forces application traffic and safety-critical position reports to
compete for the same pool of 25 kHz channel slots. Moving the application
traffic onto the dedicated 16 kHz ASM channels removes that source of air-interface
overlap from the AIS slot pool.

Offloading, however, separates only one of two contention domains. Across the
fleet, different vessels can still select overlapping transmission opportunities
that collide at the shore receiver. Within a single vessel, multiple VDES
services also share the same onboard radio equipment, where the equipment
coordinator arbitrates conflicts according to the ITU-R M.2092 service priority
order (:math:`\text{AIS} > \text{ASM} > \text{VDE-TER} > \text{VDE-SAT}`).
Dedicated ASM frequencies alleviate air-interface contention with AIS, while
local scheduling still governs equipment access—so inspect the equipment
coordinator before concluding that a missing burst was lost in the channel.

To compare the two services fairly, measure delivered application payload as the
common unit. Twelve distinct senders offering six bytes each establish a ceiling
of :math:`12 \times 6 = 72` useful bytes; an increase of 12 bytes corresponds to
two additional vessels reaching shore. Keep in mind that payload bytes alone do
not measure airtime efficiency, because AIS Message 8 and ASM Message 2 encapsulate
those six bytes in different physical frame formats.

Putting the same request into two services
------------------------------------------

The experiment evaluates how many distinct vessels a single shore station can
decode during a short, synchronized burst of application demand. Open
``VdesCoastalShowcase.ned`` in ``showcases/vdes``, which inherits the harbor
network containing a vector of vessels and a coastal base station. Although the
two rows of ships on the canvas make vessel indices easy to read, the actual
radio geometry comes from the stationary mobility parameters, ensuring identical
positions and propagation paths across both runs.

.. literalinclude:: ../../omnetpp.ini
   :language: ini
   :lines: 36-45

Every vessel instantiates both the AIS and ASM applications. The ``offload``
iteration variable activates exactly one of them to submit the six ASCII bytes
``HARBOR``, while assigning a negative send time to the other so it remains
inactive. Submissions are staggered across a narrow 275 ms interval—the first
vessel submits at 132 s and the twelfth at
:math:`132 + 11 \times 0.025 = 132.275\text{ s}`—creating intense channel
competition while preserving the exact sender order.

Do the first and last vessels finish in that order?
---------------------------------------------------

A submission timestamp records only when the application hands a payload to its
service layer; the MAC must still locate an eligible transmission opportunity.
As a result, a vessel that submits later can be decoded first at shore. In
run 0, the first decoded AIS Message 8 arrives from MMSI 244001004 at about
132.2043 s, whereas in run 1 the first decoded ASM Message 2 arrives from
MMSI 244001006 at about 132.1858 s.

When reconstructing the cumulative delivery curve from the shore application
log, retain only the first receipt per Maritime Mobile Service Identity (MMSI)
matching the expected hexadecimal payload ``484152424f52``, and discard
receptions logged at other vessels. Because a broadcast can be decoded by
multiple listeners simultaneously, an unfiltered count of matching lines can
exceed twelve.

In the AIS run, MMSIs 244001005 and 244001006 never appear at shore, whereas
both are successfully received in the ASM run. These two vessels serve as direct
starting points for tracing channel access and reception. Note that an absent
application-log entry alone cannot distinguish a locally deferred transmission
from a burst lost to interference on the air. Moreover, this single seed
illustrates one concrete outcome under the chosen timing; quantifying an average
gain across broader traffic patterns requires repeated, paired workloads.

Run the showcase
----------------

From ``showcases/vdes``, run both configurations with the INET environment
loaded, or launch either run in Qtenv to inspect the harbor interactively:

.. code-block:: sh

   inet --debug -u Cmdenv -c AsmOffloading -r 0
   inet --debug -u Cmdenv -c AsmOffloading -r 1

.. figure:: qtenv.webp
   :alt: Qtenv shows the twelve coastal vessels and the shore receiver in the ASM run.

   The ``AsmOffloading`` run 1 setup in Qtenv.

Results
-------

All twelve applications submit their payloads between 132.000 and 132.275 s.
The table below counts distinct sender MMSIs recorded in the shore application's
receive log across the 190 s simulation.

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

These figures correspond to seed set 1. Even in the ASM run, each vessel's
shared equipment coordinator still verifies local AIS commitments before
admitting an ASM RF transmission. To separate a completed local send from actual
shore delivery, cross-check each vessel's request outcome against the shore's
``Received Message 8`` or ``Received ASM Message 2`` log entry for the same
MMSI.

.. figure:: delivery-over-time.png
   :alt: Cumulative delivery steps reach ten payloads for AIS and twelve for ASM.

   Cumulative first receipt of the six-byte payload from each MMSI.
   The plot shows 132–134 s, which contains all shore receipts in both runs.
   See :ref:`vdes-showcase-figures` for the plot commands.
