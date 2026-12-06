CAN Priority Arbitration and Frame Format Scaling
=================================================

Goals
-----

Controller Area Network (CAN) uses non-destructive bitwise arbitration
(CSMA/CR) on a shared serial bus so that lower-numbered identifiers always win
medium access without wasting bus time on collisions. Over three protocol
generations — Classical CAN (8-byte payload), CAN FD (up to 64-byte payload
with optional Bit Rate Switch), and CAN XL (up to 2048-byte payload at up to
10 Mbps data phase) — the same arbitration discipline scales to multi-megabit
automotive backbones.

This showcase demonstrates two fundamental aspects of INET's CAN bus model:

1. **Priority-ordered CSMA/CR arbitration** among four contending ECUs sharing
   a 500 kbps Classical CAN bus.
2. **Payload goodput scaling** across Classical CAN, CAN FD (without and with
   BRS), and CAN XL using ISO 11898-1:2024 exact bit-stuffing frame timing.

| INET version: ``4.7``
| Source files location: `inet/showcases/can/arbitration <https://github.com/inet-framework/inet/tree/master/showcases/can/arbitration>`__

The Model
---------

The network ``CanArbitrationShowcase`` connects five ``CanNode`` ECUs to a
shared ``CanBus`` medium configured for a 500 kbps nominal arbitration phase,
2 Mbps CAN FD data phase, and 10 Mbps CAN XL data phase:

- ``brakeEcu`` (ID ``0x080``, highest priority)
- ``powertrainEcu`` (ID ``0x100``)
- ``bodyEcu`` (ID ``0x200``)
- ``telemetryEcu`` (ID ``0x300``, lowest priority)
- ``monitorEcu`` (receive-only sink accepting all CAN IDs)

Non-monitor ECUs configure ``can[0].mac.acceptanceFilter = "0x7FF/0x7FF"`` so
their MAC controllers participate in bus-level acknowledgement while rejecting
unrelated broadcast frames before upper-layer dispatch. All PHYs use
``stuffingMode = "exact"`` to compute exact bit-stuffed frame durations per
ISO 11898-1:2024.

.. figure:: media/topology.png
   :align: center
   :width: 85%

   Network topology of ``CanArbitrationShowcase`` in Qtenv.

.. literalinclude:: ../CanArbitrationShowcase.ned
   :language: ned

Five configurations in :download:`omnetpp.ini <../omnetpp.ini>` drive the
experiments over a 0.2 s simulation window (active traffic from ``t = 1 ms``
to ``t = 200 ms``):

- **PriorityArbitration**: all four transmitting ECUs start simultaneously at
  ``t = 1 ms`` with 8-byte Classical CAN frames (``brakeEcu`` and
  ``powertrainEcu`` every 2 ms, ``bodyEcu`` every 1 ms, ``telemetryEcu`` every
  0.5 ms), creating recurring multi-node contention.
- **FormatClassical**: ``brakeEcu`` transmits 8-byte CBFF frames at 500 kbps
  every 0.25 ms.
- **FormatCanFdNoBrs**: ``brakeEcu`` transmits 64-byte FBFF frames at 500 kbps
  with ``brs = false`` every 1.25 ms.
- **FormatCanFdBrs**: ``brakeEcu`` transmits 64-byte FBFF frames with
  ``brs = true`` (500 kbps arbitration / 2 Mbps data phase) every 0.40 ms.
- **FormatCanXl**: ``brakeEcu`` transmits 2048-byte CAN XL frames
  (500 kbps arbitration / 10 Mbps data phase, ``vcid = 0x2A``, ``sdt = 0x03``,
  ``af = 0x11223344``) every 2.0 ms.

Results
-------

Priority Arbitration under Contention
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In ``PriorityArbitration``, ``monitorEcu`` receives 796 valid 8-byte frames
(6,368 payload bytes). Because CSMA/CR resolves every simultaneous transmission
attempt deterministically in favor of the numerically lowest CAN ID, contention
falls strictly in priority order:

.. list-table:: Per-ECU CSMA/CR arbitration metrics (0.2 s run at 500 kbps)
   :header-rows: 1

   * - ECU
     - CAN ID
     - Send Interval
     - Frames Sent
     - Arbitration Losses
     - Mean / Max Queueing Delay
   * - ``brakeEcu``
     - ``0x080``
     - 2.0 ms
     - 100
     - 0
     - 0 µs / 0 µs
   * - ``powertrainEcu``
     - ``0x100``
     - 2.0 ms
     - 100
     - 100
     - 0 µs / 0 µs
   * - ``bodyEcu``
     - ``0x200``
     - 1.0 ms
     - 199
     - 300
     - 0 µs / 0 µs
   * - ``telemetryEcu``
     - ``0x300``
     - 0.5 ms
     - 398
     - 399
     - 154 µs / 404 µs

``brakeEcu`` never loses arbitration and incurs zero queueing delay.
``powertrainEcu`` loses once per 2 ms cycle to ``brakeEcu`` and immediately
transmits after the winning frame finishes, while ``telemetryEcu`` (lowest
priority, highest arrival rate) absorbs the remaining bus contention with up to
404 µs MAC queueing delay.

.. figure:: media/arbitration_priority.png
   :align: center
   :width: 95%

   Transmitted frame counts, arbitration loss counts, and per-ECU MAC queueing
   delays in ``PriorityArbitration``.

Frame Format Goodput Scaling
~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Keeping the nominal arbitration bitrate fixed at 500 kbps while stepping up
payload size and data-phase bitrate yields a 31.8× increase in achieved
application payload goodput at ``monitorEcu``:

.. list-table:: Payload goodput across CAN protocol generations (0.199 s active window)
   :header-rows: 1

   * - Configuration
     - Format & Data Rate
     - Payload
     - Frames Received
     - Payload Received
     - Achieved Goodput
     - Speedup
   * - ``FormatClassical``
     - CBFF @ 500 kbps
     - 8 B
     - 796
     - 6,368 B
     - 256.0 kbps
     - 1.0×
   * - ``FormatCanFdNoBrs``
     - FBFF @ 500 kbps (BRS=0)
     - 64 B
     - 159
     - 10,176 B
     - 409.1 kbps
     - 1.6×
   * - ``FormatCanFdBrs``
     - FBFF @ 500k / 2 Mbps (BRS=1)
     - 64 B
     - 497
     - 31,808 B
     - 1.279 Mbps
     - 5.0×
   * - ``FormatCanXl``
     - CAN XL @ 500k / 10 Mbps
     - 2048 B
     - 99
     - 202,752 B
     - 8.151 Mbps
     - 31.8×

.. figure:: media/format_throughput.png
   :align: center
   :width: 95%

   Achieved application payload goodput and speedup relative to Classical CAN
   across all four frame format configurations.

Reproducing the Results
-----------------------

Run all five configurations and regenerate the figures from the recorded
``.sca`` and ``.vec`` files:

.. code-block:: bash

   cd showcases/can/arbitration
   for c in PriorityArbitration FormatClassical FormatCanFdNoBrs FormatCanFdBrs FormatCanXl; do
       inet -u Cmdenv -c "$c"
   done
   python3 plot_results.py

Sources: :download:`omnetpp.ini <../omnetpp.ini>`,
:download:`CanArbitrationShowcase.ned <../CanArbitrationShowcase.ned>`,
:download:`plot_results.py <../plot_results.py>`
