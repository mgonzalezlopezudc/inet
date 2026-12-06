ISO-TP (ISO 15765-2) Diagnostics over Classical CAN and CAN FD
==============================================================

Goals
-----

Unified Diagnostic Services (UDS) and ECU firmware flashing routinely exchange
messages much larger than an 8-byte Classical CAN frame or a 64-byte CAN FD
frame. **ISO-TP (ISO 15765-2:2024)** provides segmentation, reassembly, and
Flow Control (block size ``BS`` and minimum separation time ``STmin``) above
the CAN data link layer.

This showcase demonstrates INET's ``IsoTp`` transport module and SocketCAN PCAP
capture (``LINKTYPE_CAN_SOCKETCAN``, DLT 227) by comparing an identical
256-byte diagnostic transfer over:

1. **Classical CAN** (``txDl = 8 B`` at 500 kbps)
2. **CAN FD with Bit Rate Switch** (``txDl = 64 B`` at 500 kbps / 2 Mbps)

| INET version: ``4.7``
| Source files location: `inet/showcases/can/isotp <https://github.com/inet-framework/inet/tree/master/showcases/can/isotp>`__

The Model
---------

The network ``CanIsoTpShowcase`` connects three ``CanNode`` modules to a shared
``CanBus``:

- ``diagTester``: runs ``IsoTp`` (``txCanId = 0x7E0``, ``rxCanId = 0x7E8``)
  with a ``CanApp`` configured with ``useIsoTp = true`` that sends a single
  256-byte diagnostic SDU at ``t = 2 ms``.
- ``engineEcu``: runs ``IsoTp`` (``txCanId = 0x7E8``, ``rxCanId = 0x7E0``,
  ``blockSize = 4``, ``stMin = 2`` ms) and receives the reassembled 256-byte
  SDU.
- ``busSniffer``: passively records every CAN / CAN FD frame on the bus into a
  standard SocketCAN DLT 227 PCAP file via ``recordPcap = true``.

.. figure:: media/topology.png
   :align: center
   :width: 80%

   Network topology of ``CanIsoTpShowcase`` in Qtenv.

.. literalinclude:: ../CanIsoTpShowcase.ned
   :language: ned

Two configurations in :download:`omnetpp.ini <../omnetpp.ini>` vary only the
CAN frame format and maximum payload length (``txDl``):

- **IsoTpClassicalCan**: ``frameFormat = "cbff"``, ``txDl = 8B``, capturing to
  ``results/isotp_classical.pcap``.
- **IsoTpCanFdBrs**: ``frameFormat = "fbff"``, ``brs = true``, ``txDl = 64B``,
  capturing to ``results/isotp_canfd.pcap``.

Results
-------

In both configurations, ``engineEcu`` receives and reassembles the exact
256-byte SDU. However, increasing the link payload from 8 bytes to 64 bytes
with 2 Mbps BRS dramatically reduces segmentation and Flow Control overhead:

.. list-table:: 256-byte ISO-TP transfer comparison (BS = 4, STmin = 2 ms)
   :header-rows: 1

   * - Metric
     - Classical CAN (``txDl = 8 B``)
     - CAN FD + BRS (``txDl = 64 B``)
     - Improvement
   * - First Frame (FF)
     - 1 (6 payload bytes)
     - 1 (62 payload bytes)
     - —
   * - Consecutive Frames (CF)
     - 36 (7 B × 35 + 5 B × 1)
     - 4 (63 B × 3 + 5 B × 1)
     - 9.0× fewer CFs
   * - Flow Control (FC) frames
     - 9 (1 per block of 4 CFs)
     - 1 (all 4 CFs fit in 1 block)
     - 9.0× fewer FCs
   * - Total CAN frames on wire
     - 46
     - 6
     - 7.7× fewer frames
   * - Total wire transfer time
     - 58.09 ms
     - 6.22 ms
     - 9.3× faster

.. figure:: media/isotp_comparison.png
   :align: center
   :width: 95%

   Wire-level ISO-TP frame timeline (FF, CF, FC) parsed directly from the
   recorded SocketCAN DLT 227 PCAP captures, and summary overhead comparison.

Wireshark / TShark SocketCAN Verification
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Because ``CanNode`` writes standard ``LINKTYPE_CAN_SOCKETCAN`` (DLT 227) PCAP
captures, every frame in ``results/isotp_canfd.pcap`` dissects cleanly with
standard ``tshark``:

.. code-block:: text

   1   0.000000  →  CANFD 72 ID: 2016 (0x7e0), Length: 64   # FF (62 B data)
   2   0.000113  →  CANFD 72 ID: 2024 (0x7e8), Length: 8    # FC (CTS, BS=4, STmin=2ms)
   3   0.000452  →  CANFD 72 ID: 2016 (0x7e0), Length: 64   # CF #1 (63 B data)
   4   0.002446  →  CANFD 72 ID: 2016 (0x7e0), Length: 64   # CF #2 (63 B data)
   5   0.004446  →  CANFD 72 ID: 2016 (0x7e0), Length: 64   # CF #3 (63 B data)
   6   0.006220  →  CANFD 72 ID: 2016 (0x7e0), Length: 8    # CF #4 (5 B data, padded to 8 B)

Notice that the ``STmin = 2 ms`` spacing between Consecutive Frames dominates
both transfers, and that CAN FD eliminates 8 Flow Control round-trips and 32
``STmin`` gaps by packing 62–63 payload bytes per frame.

Reproducing the Results
-----------------------

Run both configurations, inspect the captures with ``tshark``, and regenerate
the comparison figure:

.. code-block:: bash

   cd showcases/can/isotp
   inet -u Cmdenv -c IsoTpClassicalCan
   inet -u Cmdenv -c IsoTpCanFdBrs
   tshark -r - < results/isotp_canfd.pcap
   python3 plot_results.py

Sources: :download:`omnetpp.ini <../omnetpp.ini>`,
:download:`CanIsoTpShowcase.ned <../CanIsoTpShowcase.ned>`,
:download:`plot_results.py <../plot_results.py>`
