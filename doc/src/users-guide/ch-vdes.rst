VHF data exchange (VDES)
========================

The VHF Data Exchange System (VDES) model combines Class A Automatic
Identification System (AIS) reports, application-specific messages (ASM)
and VHF data exchange (VDE) on a shared packet-level medium. Terrestrial
VDE (VDE-TER) links ships and coastal stations. Satellite VDE (VDE-SAT)
extends service beyond coastal coverage.

Use :ned:`VdesVessel` for direct-UTC ships and :ned:`VdesBaseStation`
for fixed shore equipment. Give each station a unique Maritime Mobile Service
Identity (MMSI), a mobility
module, and the same UTC epoch. Connect them through a
:ned:`VdesRadioMedium` and provide an anchored geographic coordinate
system. Legacy AIS stations can use the same medium.

To see all three coastal services in a single Qtenv scene, open the
:docs:`North Light showcase <showcases/maritime-osg-vdes/doc/index.html>`.
The :ref:`visualizer guide <ug:sec:visualization:vdes-osg>` explains
how to separate radio reception from delivery at an addressed station.

Choose the service
------------------

Enable ``Vdes`` with ``VdesExamples`` for the examples below. Run from
``examples/vdes``. A station can host several services. Choose by what the
application needs to know at completion.

* For routine position reporting use :doc:`ch-ais`.
* To move an application broadcast off the AIS channels, run
  ``AisAsmOffloading`` and compare the two values of ``offload``.
* For an addressed upload under shore control, start with
  ``VdeTerControlled``. Outside coverage try ``VdeTerAutonomous``.
* When the next reachable station is a satellite, start with
  ``VdeSatAccess`` before adding a long data transfer.

.. figure:: maritime/vdes.webp
   :width: 95%
   :alt: Three vessels share the coverage of a terrestrial station and a satellite.

   Qtenv view of ``SharedChannelsWithAllocation``, run 1 in
   ``showcases/vdes``. Ship 1 has a satellite acknowledgment pending
   while the coast station has assigned an overlapping terrestrial resource.

Application-specific messages
-----------------------------

Use ``AsmSocket`` to send an ordinary broadcast, a finite or recurring
scheduled broadcast, an addressed message or a geographical multicast.
Mobile designation uses the scenario's ``fixedSchedule`` parameter.
Shore can use that schedule to send fixed traffic and advertise its
FATDMA blocks on the air. A received reservation limits a mobile's
autonomous access. The regular one-minute listen period applies before
autonomous access.

Signal bandwidth is 16 kHz for ASM and 25 kHz for AIS. The medium
integrates flat background noise over each listening band. Functional
ASM reception uses a configurable SNIR threshold. PHY modes account for
information capacity and RF duration. FEC, modulation, scrambler and the
analog effects of co-sited hardware remain abstracted.

The equipment coordinator admits one local transmission at a time.
Known AIS transmit commitments constrain ASM opportunities. When a
new AIS opportunity arises during active ASM RF, the research model
leaves the admitted frame in flight, rejects the overlapping AIS attempt,
and records the conflict. Receive attempts overlapping admitted local
RF follow the configured co-site loss policy. The examples use the
conservative profile and retain these observations when measuring
performance.

The ``examples/vdes`` configurations demonstrate mixed AIS/ASM operation,
paired Message 8 and ASM offloading workloads, and a denser traffic case.

Terrestrial VDE
---------------

Enable the optional terrestrial radios with ``enableTer = true`` and set
``utcEpochSeconds`` to a common UTC era at or after 1 January 2000.
Shore stations advertise a terrestrial bulletin board. Ships follow the
decoded service-area map and use the autonomous upper-leg map outside an
active service area. The two bulletin receive chains stay active during
the data-band transition.

In overlapping service areas, the vessel retains its selected shore.
If that shore's bulletin expires while the vessel remains in the
overlap, terrestrial data access is suspended. The vessel can resume
service with a usable bulletin from that shore or choose a shore after
leaving the overlap. Configure adjacent shores with disjoint bulletin
frames, announcement slots and assignable data lanes.

Use ``VdeSocket::sendShortData()`` for short messages and
``VdeSocket::sendSegment()`` for an allocated unsigned segment. An
addressed segment may carry up to 65,535 application bytes. Broadcast
segments use one assigned frame with up to 3,006 bytes. A controlled
ship-to-ship segment uses two independent links via shore. The sending
ship receives the first-hop result and shore records the relay outcome.

Set ``shore.terMac.duplex`` to advertise the two-leg terrestrial map.
Enable ``adaptiveMode`` on both participating MACs for functional Link
ID 17 and 19 switching. The radio model accounts for occupied symbols
and uses flat scalar bands and functional SNIR thresholds. Quantitative
mode or receiver comparisons require calibrated error curves.

Measure the effect of feedback
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In ``VdeTerRateAdaptation`` the ship offers 16,000 bytes and shore offers
15,000 bytes. Keep those lengths fixed by overriding the same configuration.
From ``examples/vdes`` run both modes.

.. code-block:: sh

   for mode in false true; do
       inet --release -u Cmdenv -c VdeTerRateAdaptation -r 0 \
           "--**.terMac.adaptiveMode=$mode" --result-dir="results/$mode" \
           --cmdenv-express-mode=false --cmdenv-event-banners=false > "$mode.log"
       grep 'terApp\]' "$mode.log"
   done

The ship submits at 35 s. Its upload reaches shore around 54.613 s with
feedback disabled and 45.013 s with feedback enabled. A decoded
recommendation can change a future assignment. It cannot change a burst
already on the air. Time the final confirmation separately from receiver
delivery.

Satellite VDE
-------------

Use :ned:`VdesSatellite` and :ned:`VdesSatelliteRadioMedium` with
:ned:`Wgs84EcefGeographicCoordinateSystem`. Positions and prescribed
trajectory samples use Earth-centered, Earth-fixed metres. A satellite
link requires line of sight above the WGS84 ellipsoid and a slant range
of at most 3,000 km. The medium applies free-space loss and one-way
propagation. Use a common UTC epoch in the vessels and satellite.

Set ``enableSat`` on a vessel and connect the application to its
satellite socket. Application selection is explicit. The vessel
acquires a complete satellite bulletin before transmitting. Pair A
carries discovery, paging, short messages and fixed-mode data sessions.
Short uplinks carry one application byte. Short downlinks carry up to
23 bytes. Addressed segments use selective acknowledgments, and the
satellite can broadcast a segment without receiver acknowledgments.

Enable sharing at the satellite and vessel to add pair C. Pair-A
control messages advertise the pair-C assignments. A vessel with
terrestrial coverage checks decoded shore maps and assignments before
sending on the shared uplink band. Pair A remains the discovery
channel. The ship coordinator applies the AIS, ASM, VDE-TER and
VDE-SAT equipment priority order.

Run ``VdeSatAccess`` for short messages, ``VdeSatDataTransfer`` for
assigned data, and ``TerrestrialSatelliteSharing`` for shared-band
operation. ``IntegratedVdes`` combines all four services and has a
matched control with VDE application traffic disabled. ``VdesScalability``
varies fleet size and includes a bounded stop/restart case.

Enable ``VdesShowcases`` for the :docs:`VDES experiments <showcases/vdes/index.html>`. They include
measured comparisons for ASM offloading, terrestrial bulletin expiry,
satellite visibility and shared-channel admission.

The satellite model uses functional packet-level reception thresholds.
Use its timing, resource and interference results within the modeled
scenario. Maritime propagation, receiver error rates and partial-band
interference need independent calibration for quantitative prediction.
