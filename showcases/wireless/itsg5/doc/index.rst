ITS-G5 vehicle and roadside communication
=========================================

Four stations share a 10 MHz ITS-G5 channel. The roadside station and
vehicles send cooperative awareness messages. The roadside application
also submits a stationary-vehicle DENM to a 38 m circle. GeoNetworking
relays the event along the road and BTP delivers it to the facilities
service of each receiver in the circle.

The ``Profile1`` configuration uses legacy 10 MHz OFDM. ``Profile2`` uses
single-stream 10 MHz NGV and EPD. In ``Mixed``, the roadside station and
relays use profile 2 and select NON_NGV_10 with LLC/SNAP for GeoNetworking,
including on forwarded packets. The final receiver uses profile 1.

Run the showcase from this directory.

.. code-block:: sh

   inet --debug -u Cmdenv -c Profile1
   inet --debug -u Cmdenv -c Profile2
   inet --debug -u Cmdenv -c Mixed

``Profile1`` writes ``results/profile1-cam.pcapng`` with the vehicle's
transmitted IEEE 802.11 MAC frames. This command finds its CAMs.

.. code-block:: sh

   tshark -n -r - -Y 'llc.type == 0x8947 && btpb.dstport == 2001' \
       -T fields -e frame.number -e wlan.da -e llc.type \
       -e geonw.ch.htype -e geonw.ch.nh -e btpb.dstport \
       < results/profile1-cam.pcapng

Use the ``Load`` configuration to replay the same 40-packet workload with
local DCC enabled and disabled. The live road runs use global CBR and
record actual CAM generation and DENM submissions.
