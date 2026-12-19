Geographic delivery of a road warning
=====================================

At 750 ms a roadside station issues a Decentralized Environmental
Notification Message (DENM) about a stationary vehicle. CAM generation
is disabled for this run. The GeoBroadcast destination is a circle with a
38 m radius centered near x = 150 m. Adjacent stations are in radio range
and the intended receiver is three hops from the roadside station.

.. figure:: figures/road-topology.png
   :align: center
   :alt: Qtenv canvas showing four stations spaced 60 meters apart along the road.

   The stations in Qtenv sit at x = 0, 60, 120, and 180 m. The two
   rightmost stations are inside the destination circle.

The first packet follows the neighbors learned from GeoNetworking
beacons. The ``relay`` forwards it toward the area. The ``vehicle``
delivers it to its own facilities service and broadcasts it to reach
the ``receiver``. BTP-B port 2002 selects the DENM service inside the
destination circle.

.. code-block:: sh

   inet --debug -u Cmdenv -c DenmGeoBroadcast -r 0
   for station in roadside relay vehicle; do
       printf '%s\n' "$station"
       tshark -n -r "results/denm-$station.pcapng" \
           -Y 'btpb.dstport == 2002 && geonw.seq_num == 0' \
           -T fields -e frame.time_epoch -e wlan.da \
           -e geonw.ch.htype -e geonw.bh.rhl -e btpb.dstport
   done

At seed set 0 the three captures show the same first GeoBroadcast
sequence and circular header type (``0x40``). The remaining hop limit
goes from 10 at the roadside station to 9 at the relay and 8 at the
vehicle. The first two MAC destinations identify individual stations.
The last is the broadcast address ``ff:ff:ff:ff:ff:ff``.

.. figure:: media/denm-forwarding.png
   :align: center
   :alt: The first DENM appears in roadside and relay unicast captures, then in the in-area vehicle broadcast capture.

   Transmission times from the three MAC captures, relative to the
   first recorded frame. The marker shape identifies the MAC destination
   mode and the labels show the GeoNetworking remaining hop limit.

The roadside application submits the same action four times, at 250 ms
intervals. Each submission gets a fresh GeoNetworking sequence number.
Forwarding postpones the next beacons, so the roadside station and relay
fall back to MAC broadcast once their advancing neighbors age out.
The two in-area stations each accept the action once and expire it at
2.75 s. The out-of-area relay forwards packets and records zero DENM
receipts. Remove the sequence-number condition from the capture filter
to see the repeats alongside the initial packet.

.. code-block:: sh

   opp_scavetool query -l -T s \
       -f 'module =~ "**.denm" AND name =~ "denm*:count"' \
       results/DenmGeoBroadcast-*.sca
