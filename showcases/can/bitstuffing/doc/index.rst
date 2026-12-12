Bit-Stuffing Sensitivity and Worst-Case Frame Timing
====================================================

Goals
-----

In Classical CAN and CAN FD, dynamic bit stuffing inserts a complementary bit
after every five consecutive identical bits to maintain clock synchronization.
Because the number of stuffed bits depends on the transmitted payload bytes,
frame wire duration varies substantially with data content — a critical factor
in worst-case response time (WCRT) analysis. CAN XL solves this in the high-speed
data phase by replacing dynamic stuffing with **fixed stuff bits**.

This showcase compares INET's ``CanPhy.stuffingMode`` options (``"none"``,
``"exact"`` with alternating ``0xAA`` vs. all-zero ``0x00`` payloads, and
``"worst-case"``) across Classical CAN, CAN FD + BRS, and CAN XL.

| INET version: ``4.7``
| Source files location: `inet/showcases/can/bitstuffing <https://github.com/inet-framework/inet/tree/master/showcases/can/bitstuffing>`__

The Model
---------

The network ``CanBitStuffingShowcase`` connects two ``CanNode`` ECUs (``txEcu``
and ``rxEcu``) across a ``CanBus`` configured at 500 kbps nominal, 2 Mbps
CAN FD data phase, and 10 Mbps CAN XL data phase. Twelve configurations in
:download:`omnetpp.ini <../omnetpp.ini>` sweep the four stuffing cases across
each protocol generation, recording exact frame completion timestamps at
``rxEcu``.

.. figure:: media/topology.png
   :align: center
   :width: 75%

   Network topology of ``CanBitStuffingShowcase`` in Qtenv.

.. literalinclude:: ../CanBitStuffingShowcase.ned
   :language: ned

Results
-------

Measured single-frame wire durations from the recorded PCAP timestamps show a
sharp architectural divide between dynamic stuffing (Classical CAN / CAN FD)
and CAN XL's fixed-stuff data phase:

.. list-table:: Measured single-frame wire duration and stuffing overhead
   :header-rows: 1

   * - Format
     - ``none``
     - ``exact`` (``0xAA``)
     - ``exact`` (``0x00``)
     - ``worst-case``
   * - Classical CAN (8 B @ 500 kbps)
     - 216 µs
     - 220 µs (+1.9%)
     - 246 µs (+13.9%)
     - 264 µs (+22.2%)
   * - CAN FD + BRS (64 B @ 500k / 2 Mbps)
     - 328 µs
     - 333 µs (+1.5%)
     - 383 µs (+16.8%)
     - 401 µs (+22.3%)
   * - CAN XL (2048 B @ 500k / 10 Mbps)
     - 1873 µs
     - 1877 µs (+0.2%)
     - 1877 µs (+0.2%)
     - 1881 µs (+0.4%)

While an all-zero payload inflates Classical CAN and CAN FD wire times by
**+13.9%** and **+16.8%** (and up to **+22.3%** in the worst case), CAN XL
exhibits **0.0% payload-dependent timing variation** (1877 µs for both ``0xAA``
and ``0x00``) because only its short nominal arbitration header uses dynamic
stuffing.

.. figure:: media/bitstuffing_overhead.png
   :align: center
   :width: 95%

   Relative bit-stuffing overhead across protocol generations (left) and
   absolute single-frame wire durations by stuffing mode (right).

Reproducing the Results
-----------------------

.. code-block:: bash

   cd showcases/can/bitstuffing
   for c in ClassicalNone ClassicalExactAA ClassicalExact00 ClassicalWorstCase \
            CanFdNone CanFdExactAA CanFdExact00 CanFdWorstCase \
            CanXlNone CanXlExactAA CanXlExact00 CanXlWorstCase; do
       inet -u Cmdenv -c "$c"
   done
   python3 plot_results.py

Sources: :download:`omnetpp.ini <../omnetpp.ini>`,
:download:`CanBitStuffingShowcase.ned <../CanBitStuffingShowcase.ned>`,
:download:`plot_results.py <../plot_results.py>`
