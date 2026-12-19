Cooperative awareness messages
==============================

A vehicle sends Cooperative Awareness Messages (CAMs) to advertise its
position, heading, and speed. Compare a parked vehicle with the same
vehicle approaching a listener at 15 m/s. Only ``vehicle`` originates
CAMs in these runs. It starts at x = 120 m and the listening ``receiver``
stays at x = 180 m. The nearby ``relay`` can also hear the sender while
within range. CAMs use GeoNetworking single-hop broadcast and BTP-B port
2001, so a station that hears a CAM delivers it locally.

.. figure:: figures/road-topology.png
   :align: center
   :alt: Qtenv canvas showing the roadside station, relay, sending vehicle, and receiver from left to right.

   The road topology in Qtenv at startup. In ``CamMoving``, the red car
   moves toward the receiver on the right.

.. code-block:: sh

   for config in CamStationary CamMoving; do
       inet --debug -u Cmdenv -c "$config" -r 0
       tshark -n -r "results/$config-cam.pcapng" -Y 'btpb.dstport == 2001' \
           -T fields -e frame.time_epoch -e its.stationId -e its.speedValue
   done

Both runs last four seconds with seed set 0. The capture records transmitted
MAC frames. Its timestamps are simulation seconds and the decoded speed
field is in cm/s.

.. figure:: media/cam-transmissions.png
   :align: center
   :alt: Timeline with three evenly spaced CAMs from the parked vehicle and ten more closely spaced CAMs from the moving vehicle.

   Each mark is one CAM in the transmitting vehicle's MAC capture.

.. list-table::
   :header-rows: 1

   * - Configuration
     - Vehicle CAMs generated
     - CAMs decoded by the receiver
     - Spacing between transmissions
   * - ``CamStationary``
     - 3
     - 3
     - About 1 s
   * - ``CamMoving``
     - 10
     - 10
     - About 300 ms

In both runs the first CAM goes out at about 1.055 s. In the moving run
the vehicle travels 4.5 m per 300 ms, crossing the 4 m motion threshold
between successive transmitted position samples. The service checks its
position every 100 ms.

Compare generation, transmission and reception at the application layer
using the scalar results. The roadside station, beyond the range of the
originating vehicle in these runs, decodes zero CAMs.

.. code-block:: sh

   opp_scavetool query -l -T s \
       -f 'module =~ "**.cam" AND name =~ "cam*:count"' \
       results/CamStationary-*.sca results/CamMoving-*.sca
