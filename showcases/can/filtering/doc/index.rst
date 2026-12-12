CAN XL Virtual Channels and Hardware Acceptance Filtering
=========================================================

Goals
-----

Modern zonal automotive backbones multiplex multiple functional domains onto a
single high-speed CAN XL bus alongside legacy Classical CAN traffic.
ISO 11898-1:2024 adds an 8-bit **Virtual CAN Network ID (``VCID``)** and a
32-bit **Acceptance Field (``AF``)** to CAN XL frames so MAC hardware filters
can discard unrelated domains before interrupting the host ECU.

This showcase demonstrates INET's ``CanAcceptanceFilter``
(``id/mask@vcid/vcidMask:af/afMask``) isolating three CAN XL virtual channels
and one Classical CAN stream on a shared 500 kbps / 10 Mbps backbone.

| INET version: ``4.7``
| Source files location: `inet/showcases/can/filtering <https://github.com/inet-framework/inet/tree/master/showcases/can/filtering>`__

The Model
---------

The network ``CanFilteringShowcase`` connects a central ``gatewayEcu`` and
four domain ECUs to a shared ``CanBus``:

- ``gatewayEcu`` transmits four concurrent streams over 0.2 s (190 frames /
  117,920 payload bytes total):
  - CAN XL ``VCID=0x10``, ``AF=0xA1000001`` (ADAS radar, 512 B every 4 ms)
  - CAN XL ``VCID=0x20``, ``AF=0xB2000002`` (Powertrain, 256 B every 5 ms)
  - CAN XL ``VCID=0x30``, ``AF=0xC3000003`` (Infotainment, 1024 B every 2.5 ms)
  - Classical CAN ``ID=0x110`` (Legacy chassis status, 8 B every 10 ms)
- Each domain ECU configures ``can[0].mac.acceptanceFilter`` in
  ``VirtualChannelFiltering`` (and leaves it empty in
  ``UnfilteredComparison``).

.. figure:: media/topology.png
   :align: center
   :width: 85%

   Network topology of ``CanFilteringShowcase`` in Qtenv.

.. literalinclude:: ../CanFilteringShowcase.ned
   :language: ned

Results
-------

In ``UnfilteredComparison``, every ECU's application receives all 190 bus
frames (117,920 B). Enabling hardware acceptance filtering in
``VirtualChannelFiltering`` delivers only each ECU's subscribed virtual
channel or legacy ID:

.. list-table:: Per-ECU hardware acceptance filtering results (0.2 s run)
   :header-rows: 1

   * - ECU
     - ``acceptanceFilter`` Rule
     - MAC RX
     - App RX
     - MAC Dropped
     - App Payload
   * - ``adasEcu``
     - ``0x0/0x0@0x10/0xFF:0xA1000000/0xFF000000``
     - 190
     - 50
     - 140 (73.7%)
     - 25,600 B
   * - ``powertrainEcu``
     - ``0x0/0x0@0x20/0xFF:0xB2000000/0xFF000000``
     - 190
     - 40
     - 150 (78.9%)
     - 10,240 B
   * - ``infotainmentEcu``
     - ``0x0/0x0@0x30/0xFF:0xC3000000/0xFF000000``
     - 190
     - 80
     - 110 (57.9%)
     - 81,920 B
   * - ``legacyEcu``
     - ``0x110/0x7FF``
     - 190
     - 20
     - 170 (89.5%)
     - 160 B

For ``legacyEcu``, MAC filtering removes **89.5%** of frames and **99.86%** of
payload bytes (117,920 B down to 160 B) before upper-layer dispatch.

.. figure:: media/filtering_isolation.png
   :align: center
   :width: 95%

   Per-ECU MAC-filtered vs. delivered frame counts (left) and upper-layer
   payload volume comparison (right).

SocketCAN DLT 227 PCAP Dissection
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

``gatewayEcu`` records the mixed CAN XL + Classical CAN backbone to
``results/canxl_backbone.pcap``, which dissects cleanly in ``tshark``:

.. code-block:: text

   1   0.000000  →  CANXL 524  Priority: 256 (0x100), VCID: 16 (0x10), Length: 512
   2   0.000531  →  CANXL 1036 Priority: 768 (0x300), VCID: 48 (0x30), Length: 1024
   3   0.001513  →  CANXL 268  Priority: 512 (0x200), VCID: 32 (0x20), Length: 256
   4   0.002000  →  CAN 16     ID: 272 (0x110), Length: 8

Reproducing the Results
-----------------------

.. code-block:: bash

   cd showcases/can/filtering
   inet -u Cmdenv -c VirtualChannelFiltering
   inet -u Cmdenv -c UnfilteredComparison
   tshark -r - -c 6 < results/canxl_backbone.pcap
   python3 plot_results.py

Sources: :download:`omnetpp.ini <../omnetpp.ini>`,
:download:`CanFilteringShowcase.ned <../CanFilteringShowcase.ned>`,
:download:`plot_results.py <../plot_results.py>`
