Access profiles on a shared channel
===================================

The same four-station road scenario runs with live CAMs, a roadside
DENM, and GeoNetworking congestion reporting. The access layer can send
legacy 10 MHz OFDM or 10 MHz NGV (next-generation vehicular) frames.
The mixed run compares a profile 2 station using the backward-compatible
``NON_NGV_10`` format with one using native NGV. Profile 2 selects the
format when each GeoNetworking packet enters the LLC, including relay
output. All stations use the same channel and operate outside the context
of a basic service set (OCB).

.. figure:: figures/road-topology.png
   :align: center
   :alt: The Qtenv road topology with the final receiver on the right.

   In ``Mixed`` and ``MixedNgv``, the rightmost station stays on profile 1
   while the other stations operate on profile 2.

.. code-block:: sh

   for config in Profile1 Profile2 Mixed MixedNgv; do
       inet --debug -u Cmdenv -c "$config" -r 0
   done

The table gives facilities-layer notifications at the final ``receiver``
for the four-second runs at seed set 0.

.. figure:: media/profile-delivery.png
   :align: center
   :alt: The receiver decodes three CAMs and accepts one DENM action in Profile1, Profile2, and Mixed. Both counts are zero in MixedNgv.

   The receiver's application-layer counters show the effect of the
   profile 2 transmission format in the two mixed runs.

.. list-table::
   :header-rows: 1

   * - Configuration
     - Profile at roadside, relay, vehicle
     - Profile at receiver
     - Format used at vehicle
     - CAMs received
     - DENMs accepted
   * - ``Profile1``
     - 1
     - 1
     - Legacy OFDM with LLC/SNAP
     - 3
     - 1
   * - ``Profile2``
     - 2
     - 2
     - NGV with EtherType Protocol Discrimination (EPD)
     - 3
     - 1
   * - ``Mixed``
     - 2
     - 1
     - ``NON_NGV_10`` with LLC/SNAP
     - 3
     - 1
   * - ``MixedNgv``
     - 2
     - 1
     - NGV with EPD
     - 0
     - 0

Run the following command to compare the decoded deliveries. The
``datarateSelected:vector`` result under ``vehicle.wlan.mac.hcf`` also
shows the selected data rates. Legacy and ``NON_NGV_10`` transmissions
use 6 Mb/s here, while native NGV uses 6.5 Mb/s.

.. code-block:: sh

   opp_scavetool query -l -T s \
       -f 'module =~ "**.receiver.*" AND (name =~ "camReceived:count" OR name =~ "denmReceived:count")' \
       results/Profile1-*.sca results/Profile2-*.sca results/Mixed-*.sca results/MixedNgv-*.sca

``Profile1`` also writes an IEEE 802.11 MAC capture of the vehicle's
transmissions. The CAMs have a broadcast destination, GeoNetworking
EtherType ``0x8947``, single-hop header type ``0x50``, BTP-B next-header
value 2, and destination port 2001.

.. code-block:: sh

   tshark -n -r results/profile1-cam.pcapng \
       -Y 'llc.type == 0x8947 && btpb.dstport == 2001' \
       -T fields -e frame.number -e wlan.da -e llc.type \
       -e geonw.ch.htype -e geonw.ch.nh -e btpb.dstport
