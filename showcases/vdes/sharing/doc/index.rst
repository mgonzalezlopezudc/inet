Sharing Terrestrial and Satellite VDE Resources
===============================================

Can a vessel receive its satellite payload on schedule and still keep the
satellite waiting for confirmation? Under ITU-R M.2092, terrestrial VHF Data
Exchange (VDE-TER) and satellite VHF Data Exchange (VDE-SAT) can share radio
spectrum through paired uplink and downlink channels. Even after an
uninterrupted satellite downlink, the receiving vessel still requires a clear
uplink opportunity to transmit its acknowledgment—and on shared spectrum,
terrestrial allocations take priority.

In this showcase, a coast station advertises a terrestrial channel map while a
satellite pages ship 1 and delivers an 1,800-byte segment. The two runs of
``SharedChannels`` share the exact same traffic and satellite track: run 0
carries satellite data and acknowledgments on dedicated **pair A** (50 kHz,
Link ID 25), whereas run 1 moves those bursts onto wider, terrestrial-shared
**pair C** (100 kHz, Link ID 28) while keeping paging and grants on pair A.

``SharedChannelsWithAllocation`` keeps pair C active and replaces ship 0's
short terrestrial request with a 300-byte controlled upload. The shore
station's grant activates terrestrial lane 5 from 129.6 to 136.8 s, overlapping
ship 1's first pair-C acknowledgment opportunity at 136.133 s on the shared
uplink band. Because ship 1 has decoded the terrestrial grant, it defers that
conflicting reply and transmits its acknowledgment only after the next
satellite grant—even though the 1,800-byte downlink was already delivered once
at 127.992 s.

.. figure:: exchange.svg
   :width: 100%
   :alt: Shore to Ship 0, Terrestrial grant. Ship 0 to Shore, 300-byte upload. Satellite to Ship 1, 1,800-byte downlink. Ship 1 to Satellite, Acknowledgment.

   Two exchanges share an uplink resource. Ship 1 hears the terrestrial grant
   for ship 0 and defers its own reply to the satellite.

.. video:: sharing-packets.mp4
   :width: 100%
   :align: center

   ``SharedChannelsWithAllocation``, run 1. The terrestrial allocation blocks
   the reply at 136.133 s. Ship 1 waits for the next satellite grant and
   replies at 155.333 s.

Read a grant in three dimensions
--------------------------------

Every VDES resource assignment defines a region in three dimensions: **when**
it is active in time, **where** it sits in frequency, and **in which direction**
(uplink or downlink) the burst travels. Visualized on a time-frequency grid, a
terrestrial allocation forms a reserved rectangle. Overlapping in time alone
does not create a conflict if the frequency bands are disjoint; a conflict
arises only when a candidate satellite reply lands inside the same shared
uplink band during the reserved window.

Testing the first pair-C acknowledgment opportunity at 136.133 s makes the
overlap concrete: it arrives :math:`136.8 - 136.133 = 0.667\text{ s}` before
the terrestrial allocation ends. Because ship 1 decoded the shore grant, its
MAC keeps the transmitter silent rather than colliding with the terrestrial
uplink. Whenever a reply seems delayed, check for a suppressed transmission at
the ship before attributing the delay to radio loss.

Notice also that the downlink payload had already been delivered to ship 1's
application at 127.992 s. Waiting for a later acknowledgment opportunity extends
how long the *sender* remains uncertain, without altering the *receiver's*
first delivery time. Tracking acknowledgments and distinct delivered bytes
separately keeps these two metrics clear when comparing channel pairs.

Separating channel sharing from a larger data block
---------------------------------------------------

A dual-service VDES terminal reconciles two independent scheduling authorities:
a coast station assigning terrestrial resources and a satellite offering return
opportunities. To prevent harmful interference on shared frequencies, the ship
must combine both schedules before keying the transmitter.

The showcase isolates two distinct effects across three experiments:

1. ``SharedChannels`` run 0 (sharing disabled) sends the 1,800-byte downlink
   over **pair A** using **Link ID 25** (50 kHz, 597 information bytes per
   90-slot burst), requiring 4 fragments.
2. ``SharedChannels`` run 1 (sharing enabled) moves the data and acknowledgment
   to **pair C** using **Link ID 28** (100 kHz, 2,640 information bytes per
   90-slot burst) while retaining control messages on pair A. Because Link ID 28
   carries a much larger information block, the entire 1,800-byte segment fits
   into a single fragment.
3. ``SharedChannelsWithAllocation`` run 1 keeps pair C and Link ID 28 fixed and
   introduces an allocated terrestrial upload, giving the shore station a reason
   to reserve the overlapping uplink lane. Comparing experiment 3 against
   experiment 2 isolates the pure effect of the terrestrial reservation.

.. literalinclude:: ../../omnetpp.ini
   :language: ini
   :lines: 125-131

Read the addresses before interpreting the conflict
---------------------------------------------------

Pay close attention to station identities: ship 0 requests the terrestrial
upload, whereas ship 1 receives the satellite downlink. The reserved
terrestrial lane belongs to a *different* vessel from the one scheduled to
acknowledge the satellite. A conflict check that inspected only ship 1's own
transmit queue would miss the overlap entirely; compliance depends on ship 1
decoding the shore station's broadcast grant and avoiding the reserved uplink
opportunity.

Taking the satellite's 100 s submission as the time origin, pair C delivers the
segment at 127.992 s (27.992 s elapsed). Without an overlapping terrestrial
grant, confirmation arrives at 136.261 s—8.269 s after delivery. With the
overlapping grant, ship 1 skips 136.133 s and replies at the next opportunity,
155.333 s; the difference :math:`155.333 - 136.133 = 19.200\text{ s}` matches
the exact extra latency visible in the confirmation bars.

**Test a competing explanation.** If ship 1 had actually transmitted at
136.133 s and lost the burst to interference at the satellite, the RF trace
would show a transmission start at ship 1 followed by a failed reception. The
complete absence of an RF start at 136.133 s in the timeline below proves local
deferral—and explains why sender confirmation takes longer without any second
application delivery.

Run the showcase
----------------

From ``showcases/vdes``, run both channel pairs in each configuration. See
:ref:`vdes-showcase-figures` to capture the debug traces used for the plots:

.. code-block:: sh

   for config in SharedChannels SharedChannelsWithAllocation; do
       for run in 0 1; do
           inet --debug -u Cmdenv -c "$config" -r "$run"
       done
   done

.. figure:: qtenv.webp
   :alt: Qtenv shows the shore station, satellite, and three vessels in the overlapping-grant run.

   The ``SharedChannelsWithAllocation`` run 1 setup in Qtenv.

Results
-------

.. list-table::
   :header-rows: 1

   * - Satellite data path
     - Data fragments
     - First acknowledgment RF (s)
     - Sender confirms (s)
   * - Pair A, Link ID 25
     - 4
     - 136.133
     - 196.261
   * - Pair C, Link ID 28
     - 1
     - 136.133
     - 136.261
   * - Pair C, Link ID 28 with overlapping terrestrial grant
     - 1
     - 155.333
     - 155.461

Although all three runs carry the same 1,800-byte segment, Link ID 28's larger
information block reduces the transfer from four fragments to one. Across both
pair-C runs, ship 1 receives the payload at the exact same instant (127.992 s);
the 19.2 s shift in sender confirmation comes solely from deferring the
conflicting uplink acknowledgment.

.. figure:: downlink-latency.png
   :alt: Pair A confirms in 96.261 seconds. Pair C confirms in 36.261 seconds without a terrestrial grant and in 55.461 seconds with the grant.

   Time from downlink submission to complete delivery at ship 1 and
   confirmation at the satellite. The overlapping grant adds 19.2 s to
   confirmation with pair C.

.. figure:: shared-acknowledgment.png
   :alt: Two pair-C timelines showing the terrestrial grant and later satellite acknowledgment.

   Selected RF starts from the debug traces, with the first shared
   acknowledgment opportunity marked in both runs.
