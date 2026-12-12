Safety-Critical Control vs. Background Traffic (Non-Preemptive Blocking)
========================================================================

Goals
-----

On a CAN bus, CSMA/CR arbitration guarantees that the lowest-numbered CAN ID
always wins the next arbitration round. However, once a lower-priority frame
wins the bus, transmission is **non-preemptive**: even the highest-priority
safety-critical frame must wait until the currently active frame finishes on
the wire.

This showcase quantifies non-preemptive blocking experienced by a 1 ms
safety-critical control loop (``ID 0x080``) when sharing a 500 kbps nominal
bus with three different background workloads:

1. **ISO-TP over Classical CAN** (1024 B diagnostic download in 8 B frames at
   500 kbps)
2. **ISO-TP over CAN FD + BRS** (1024 B diagnostic download in 64 B frames at
   2 Mbps data phase)
3. **CAN XL bulk streaming** (2048 B frames at 10 Mbps data phase)

| INET version: ``4.7``
| Source files location: `inet/showcases/can/coexistence <https://github.com/inet-framework/inet/tree/master/showcases/can/coexistence>`__

The Model
---------

The network ``CanCoexistenceShowcase`` connects five ``CanNode`` ECUs to a
shared ``CanBus`` (500 kbps nominal, 2 Mbps CAN FD, 10 Mbps CAN XL):

- ``safetyEcu``: sends 8-byte Classical CAN frames (ID ``0x080``) every 1 ms
  throughout the 0.25 s run.
- ``diagTester`` and ``targetEcu``: exchange a 1024-byte ISO-TP transfer
  (``0x7E0`` / ``0x7E8``, ``BS = 4``, ``STmin = 1 ms``).
- ``bulkEcu``: transmits 2048-byte CAN XL frames (ID ``0x300``) every 3.1 ms
  in ``ControlWithCanXlBulk``.
- ``monitorEcu``: records a SocketCAN DLT 227 PCAP capture used to measure the
  exact wire-level blocking delay of every ``0x080`` frame.

.. figure:: media/topology.png
   :align: center
   :width: 85%

   Network topology of ``CanCoexistenceShowcase`` in Qtenv.

.. literalinclude:: ../CanCoexistenceShowcase.ned
   :language: ned

Results
-------

Comparing the actual arrival time of each ``0x080`` frame against its ideal
uncontended 1 ms schedule reveals how strongly frame duration governs
worst-case blocking:

.. list-table:: Non-preemptive blocking on safety control loop ``0x080`` (249 frames)
   :header-rows: 1

   * - Configuration
     - Background Workload
     - Mean Blocking
     - 99th Percentile
     - Max Blocking
   * - ``ControlAlone``
     - None (baseline)
     - 0.0 µs
     - 0.0 µs
     - 0.0 µs
   * - ``ControlWithIsoTpCanFd``
     - 1024 B ISO-TP (CAN FD 64 B @ 2 Mbps)
     - 2.3 µs
     - 129.0 µs
     - 135.0 µs
   * - ``ControlWithIsoTpClassical``
     - 1024 B ISO-TP (Classical 8 B @ 500 kbps)
     - 10.8 µs
     - 150.0 µs
     - 156.0 µs
   * - ``ControlWithCanXlBulk``
     - 2048 B CAN XL bulk (@ 10 Mbps)
     - 645.2 µs
     - 1783.0 µs
     - 1783.0 µs

Two results stand out:

- Switching background ISO-TP diagnostics from Classical CAN to **CAN FD + BRS**
  not only finishes the 1024-byte transfer much faster, it also *reduces*
  mean blocking on ``0x080`` by **4.7×** (from 10.8 µs to 2.3 µs).
- By contrast, mixing **2048-byte CAN XL** frames onto the same bus introduces
  up to **1.78 ms** of non-preemptive blocking — exceeding the 1 ms control
  period even though ``0x080`` has strictly higher arbitration priority.

.. figure:: media/coexistence_blocking.png
   :align: center
   :width: 95%

   Per-frame blocking delay timeline and mean/worst-case summary for ``0x080``
   across all four coexistence scenarios.

Reproducing the Results
-----------------------

.. code-block:: bash

   cd showcases/can/coexistence
   for c in ControlAlone ControlWithIsoTpClassical ControlWithIsoTpCanFd ControlWithCanXlBulk; do
       inet -u Cmdenv -c "$c"
   done
   python3 plot_results.py

Sources: :download:`omnetpp.ini <../omnetpp.ini>`,
:download:`CanCoexistenceShowcase.ned <../CanCoexistenceShowcase.ned>`,
:download:`plot_results.py <../plot_results.py>`
