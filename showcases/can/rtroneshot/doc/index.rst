On-Demand RTR Polling and MAC One-Shot Mode
===========================================

Goals
-----

Classical CAN provides two complementary mechanisms for managing sensor traffic
and real-time freshness:

1. **Remote Transmission Requests (``RTR = 1``)**: a master ECU requests a
   specific CAN ID on demand, and the owning sensor ECU replies automatically
   with a data frame (``autoReplyRtr = true``), avoiding continuous periodic
   bus load when readings are only needed occasionally.
2. **MAC One-Shot Mode (``oneShotMode = true``)**: instead of automatically
   retransmitting a frame that loses arbitration, the MAC controller discards
   the contended sample so stale sensor data does not delay the next fresh
   periodic sample.

| INET version: ``4.7``
| Source files location: `inet/showcases/can/rtroneshot <https://github.com/inet-framework/inet/tree/master/showcases/can/rtroneshot>`__

The Model
---------

The network ``CanRtrOneShotShowcase`` connects ``masterEcu``, ``sensorEcu``,
``highPrioEcu``, and ``monitorEcu`` to a 500 kbps Classical CAN ``CanBus``:

- **RtrOnDemandPolling** vs. **PeriodicStreaming**: compares polling
  ``sensorEcu`` (ID ``0x120``) every 10 ms via ``rtr = true`` /
  ``autoReplyRtr = true`` against streaming ``0x120`` periodically every 1 ms
  over a 0.1 s run.
- **NormalRetryMode** vs. **OneShotMode**: ``highPrioEcu`` (ID ``0x080``, 2 ms
  period) contends with ``sensorEcu`` (ID ``0x200``, 1 ms period) on every
  other sample; ``OneShotMode`` sets ``sensorEcu.can[0].mac.oneShotMode = true``.

.. figure:: media/topology.png
   :align: center
   :width: 85%

   Network topology of ``CanRtrOneShotShowcase`` in Qtenv.

.. literalinclude:: ../CanRtrOneShotShowcase.ned
   :language: ned

Results
-------

.. list-table:: RTR polling and one-shot arbitration comparison (0.1 s run)
   :header-rows: 1

   * - Configuration
     - Total Bus Frames
     - Sensor App Samples
     - Sensor MAC TX
     - Sensor Arb. Losses
   * - ``RtrOnDemandPolling``
     - 18 (9 RTR + 9 Data)
     - 9
     - 9
     - 9
   * - ``PeriodicStreaming``
     - 99
     - 100
     - 100
     - 0
   * - ``NormalRetryMode``
     - 149
     - 100
     - 100
     - 50
   * - ``OneShotMode``
     - 99
     - 100
     - 50
     - 50

- On-demand RTR polling cuts bus frame count by **81.8%** (18 vs. 99 frames).
  In ``results/rtr_polling.pcap``, ``tshark`` dissects each request/reply pair
  directly via the SocketCAN ``CAN_RTR_FLAG``:

.. code-block:: text

   1   0.000000  →  CAN 16 ID: 288 (0x120), Length: 8 (Remote Transmission Request)
   2   0.000224  →  CAN 16 ID: 288 (0x120), Length: 8
   3   0.010000  →  CAN 16 ID: 288 (0x120), Length: 8 (Remote Transmission Request)
   4   0.010224  →  CAN 16 ID: 288 (0x120), Length: 8

- Under contention with ``highPrioEcu`` (50 collisions in 0.1 s),
  ``NormalRetryMode`` retransmits all 50 delayed samples (100 MAC transmissions),
  whereas ``OneShotMode`` drops all 50 contended samples immediately (50 MAC
  transmissions, zero stale retries).

.. figure:: media/rtr_oneshot.png
   :align: center
   :width: 95%

   Bus frame count reduction with RTR polling (left) and sensor MAC behavior
   under arbitration loss in normal retry vs. one-shot mode (right).

Reproducing the Results
-----------------------

.. code-block:: bash

   cd showcases/can/rtroneshot
   for c in RtrOnDemandPolling PeriodicStreaming NormalRetryMode OneShotMode; do
       inet -u Cmdenv -c "$c"
   done
   tshark -r - -c 6 < results/rtr_polling.pcap
   python3 plot_results.py

Sources: :download:`omnetpp.ini <../omnetpp.ini>`,
:download:`CanRtrOneShotShowcase.ned <../CanRtrOneShotShowcase.ned>`,
:download:`plot_results.py <../plot_results.py>`
