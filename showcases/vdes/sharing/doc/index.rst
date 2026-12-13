Sharing Terrestrial and Satellite VDE Resources
===============================================

Can a ship receive its data on time and still keep the satellite
waiting? In the VHF Data Exchange System (VDES), terrestrial and
satellite VHF data exchange (VDE) can draw on the same frequencies.
A channel pair gives traffic a path in each direction. Even after
a clear downlink, the ship needs an uplink opportunity to reply.

A shore station advertises a terrestrial map while a satellite pages
ship 1 and sends it a 1,800-byte segment. The two runs of
``SharedChannels`` use the same traffic and track. Run 0 carries
satellite data and its acknowledgment on pair A. Run 1 uses pair C
for those bursts and retains pair-A paging and grants.

``SharedChannelsWithAllocation`` replaces ship 0's terrestrial short
request with a 300-byte controlled upload. The shore's grant makes
terrestrial lane 5 active from 129.6 to 136.8 s. The pair-C
acknowledgment opportunity at 136.133 s overlaps that grant on the
shared uplink band. Ship 1 has decoded the grant and skips the first
shared acknowledgment opportunity. It acknowledges after the next
satellite grant. The 1,800-byte segment is delivered once, at 127.992 s.

.. figure:: exchange.svg
   :width: 100%
   :alt: Shore to Ship 0, Terrestrial grant. Ship 0 to Shore, 300-byte upload. Satellite to Ship 1, 1,800-byte downlink. Ship 1 to Satellite, Acknowledgment.

   Two exchanges share an uplink resource. Ship 1 hears the terrestrial grant
   for ship 0 and defers its own reply to the satellite.

Read a grant in three dimensions
--------------------------------

A resource assignment specifies **when**, **where in frequency** and
**in which direction** a burst can occur. Draw the terrestrial
allocation as a rectangle on a time-frequency plot. Place a candidate
satellite reply at its scheduled time on the corresponding uplink.
A time overlap by itself is insufficient if the bands are disjoint.

Now test the first reply at 136.133 s. It lies 0.667 s before the
terrestrial allocation ends. On the shared uplink the ship knows
about the conflict from the decoded grant, so the reply stays silent.
Look for a missing transmission at the ship before attributing a
missing reception to radio loss.

The downlink segment had already arrived at 127.992 s. Waiting for
a later reply opportunity extends the time the sender remains
uncertain. It cannot change the first delivery time of that segment.
Track acknowledgments and distinct delivered bytes separately when
comparing the channel pairs.

Separating channel sharing from a larger data block
---------------------------------------------------

A dual-service terminal has two sources of scheduling information.
A terrestrial station can assign resources to a ship. A satellite
can independently offer time for a reply. To avoid a conflicting
transmission the terminal has to bring those decisions together
before it uses the radio.

Keep track of three experiments. First run ``SharedChannels``
with sharing disabled. This uses pair A for the satellite transfer.
Then enable sharing so the satellite data and acknowledgment use
pair C. The control messages still use pair A. This comparison
changes the format used for data as well as the resource pair.
A Link ID identifies the burst format. Different information block
sizes mean the same segment may require different numbers of
fragments.

The third experiment keeps pair C and changes the terrestrial
workload. An allocated upload now gives the shore station a reason
to issue a grant covering the relevant resource. Compare it with
the second experiment to isolate the effect of this reservation.

.. literalinclude:: ../../omnetpp.ini
   :language: ini
   :lines: 125-131

Read the addresses before interpreting the conflict
----------------------------------------------------

Ship 0 requests the terrestrial upload. Ship 1 is the destination
of the satellite segment. The reserved lane belongs to a different
ship from the one that would send the satellite acknowledgment.
A rule that checked only ship 1's own transmit queue would therefore
miss the conflict. What matters is that ship 1 decoded the allocation
and can avoid the reserved opportunity.

Use the satellite's 100 s submission as the time origin. With pair C
the receiver finishes at 127.992 s, an elapsed 27.992 s. With no
overlapping grant, confirmation at 136.261 s takes another 8.269 s.
With the grant, the new opportunity starts at 155.333 s. Subtracting
the two possible reply starts gives 19.200 s, exactly the extra
time seen in the confirmation bars.

**Test a competing explanation.** If the first transmission had
been attempted and lost at the satellite, we would expect to see an
RF start at ship 1 followed by an unsuccessful reception. Inspect
the RF timeline below. The missing start at 136.133 s is evidence
of deferral. It also explains why a successful data transfer can
show a longer completion time without another application delivery.

Run the showcase
----------------

From ``showcases/vdes``, run both channel pairs in each configuration.
See :ref:`vdes-showcase-figures` to capture the traces for the plots.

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

With the same 1,800-byte segment, the two modes need different fragment
counts because Link ID 28 has a larger information block. The payload
reaches ship 1 at the same time in both pair-C runs. The later result
with the grant comes from the delayed acknowledgment.

.. figure:: downlink-latency.png
   :alt: Pair A confirms in 96.261 seconds. Pair C confirms in 36.261 seconds without a terrestrial grant and in 55.461 seconds with the grant.

   Time from downlink submission to complete delivery at ship 1 and
   confirmation at the satellite. The overlapping grant adds 19.2 s to
   confirmation with pair C.

.. figure:: shared-acknowledgment.png
   :alt: Two pair-C timelines showing the terrestrial grant and later satellite acknowledgment.

   Selected RF starts from the debug traces, with the first shared
   acknowledgment opportunity marked in both runs.
