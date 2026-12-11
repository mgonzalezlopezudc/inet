CAN Error Confinement and Bus-Off Recovery
==========================================

Goals
-----

ISO 11898-1:2024 Clauses 8.1.4.2–8.1.4.4 define error counting and
fault-confinement state transitions.
Every CAN controller maintains a Transmit Error Counter (TEC) and a Receive
Error Counter (REC) that drive transitions between **Error Active**,
**Error Passive**, and **Bus-Off**. A malfunctioning ECU whose transmitter
repeatedly corrupts the bus is automatically isolated into Bus-Off so that
healthy ECUs can continue communicating. After a restart request, bus
re-integration uses 128 occurrences of the idle condition, each consisting
of 11 consecutive recessive bits, as specified in Clauses 6.6.7.5 and 8.1.4.4.

This showcase demonstrates INET's CAN error-confinement state machine in two
scenarios:

1. **Bus-Off isolation and recovery**: 32 consecutive injected transmit errors
   drive a faulty ECU through Error Passive into Bus-Off while a healthy ECU
   continues delivering frames uninterrupted, followed by INET's automatic
   128 × 11-bit Bus-Off recovery.
2. **Error Passive transition and gradual recovery**: 16 injected transmit
   errors push a CAN FD transmitter to the Error Passive boundary
   (``TEC = 128``, setting the ``ESI`` bit), after which error-free frames
   decrement both the transmitter's ``TEC`` and the receiver's ``REC``.

| INET version: ``4.7``
| Source files location: `inet/showcases/can/errorconfinement <https://github.com/inet-framework/inet/tree/master/showcases/can/errorconfinement>`__

The Model
---------

The network ``CanErrorConfinementShowcase`` connects three ``CanNode`` ECUs to
a 500 kbps ``CanBus``:

- ``faultyEcu``: transmits periodic frames (ID ``0x100``) and uses
  ``can[0].phy.errorFrameSchedule`` to inject deterministic transmit errors on
  scheduled transmission attempts.
- ``healthyEcu``: transmits periodic Classical CAN frames (ID ``0x222``) every
  2 ms in ``BusOffIsolationAndRecovery``.
- ``observerEcu``: receives all valid frames and records its own ``REC``
  evolution alongside ``faultyEcu``'s ``TEC`` and ``canErrorState`` vectors.

.. figure:: media/topology.png
   :align: center
   :width: 80%

   Network topology of ``CanErrorConfinementShowcase`` in Qtenv.

.. literalinclude:: ../CanErrorConfinementShowcase.ned
   :language: ned

Two configurations are defined in :download:`omnetpp.ini <../omnetpp.ini>`:

- **BusOffIsolationAndRecovery**: injects 32 transmit errors on ``faultyEcu``
  (``errorFrameSchedule = "1,2,...,32"``) while ``healthyEcu`` sends 8-byte
  frames every 2 ms over a 30 ms simulation.
- **ErrorPassiveRecovery**: injects 16 transmit errors on ``faultyEcu`` sending
  16-byte CAN FD BRS frames every 1 ms, then allows normal error-free
  transmissions for the remainder of the 30 ms run.

Results
-------

Bus-Off Isolation and 128 × 11-Bit Recovery
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In ``BusOffIsolationAndRecovery``, each injected transmit error increments
``faultyEcu``'s ``TEC`` by ``+8`` (and increments ``REC`` by ``+1`` on
receiving nodes):

- At the 16th error (``TEC = 128``), ``faultyEcu`` transitions from
  **Error Active (0)** to **Error Passive (1)**.
- At the 32nd error (``TEC = 256 > 255``), ``faultyEcu`` enters **Bus-Off (2)**
  and disconnects its transmitter from the bus.
- After observing 128 × 11 recessive bits (``2.816 ms`` at 500 kbps),
  ``faultyEcu`` resets ``TEC = 0`` and returns to **Error Active (0)** at
  ``t = 8.390 ms``, resuming normal frame transmission.
- Throughout the fault burst and isolation period, ``healthyEcu`` transmits all
  15 of its scheduled ``0x222`` frames, and ``observerEcu`` receives 28 valid
  frames (15 from ``healthyEcu`` and 13 post-recovery frames from
  ``faultyEcu``).

Error Passive and Counter Decrement
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In ``ErrorPassiveRecovery``, ``faultyEcu`` reaches ``TEC = 128`` (**Error
Passive**) after its 16th injected error, while ``observerEcu``'s ``REC`` rises
to ``16``. Once the scheduled fault burst ends:

- The very next error-free CAN FD transmission decrements ``faultyEcu``'s
  ``TEC`` from ``128`` to ``127``, returning ``faultyEcu`` to **Error Active**
  at ``t = 2.786 ms``.
- Subsequent successful frames decrement ``TEC`` by ``-1`` per frame (reaching
  ``99`` at ``t = 29.138 ms``) and decrement ``observerEcu``'s ``REC`` by
  ``-1`` per received frame back to ``0`` at ``t = 16.138 ms``.

.. figure:: media/tec_error_state.png
   :align: center
   :width: 95%

   Top: ``TEC`` ramp, Bus-Off isolation window (2.82 ms), and automatic
   recovery in ``BusOffIsolationAndRecovery``. Bottom: ``TEC`` and ``REC``
   evolution across the Error Passive boundary in ``ErrorPassiveRecovery``.

Reproducing the Results
-----------------------

Run both configurations and regenerate the error-counter figure:

.. code-block:: bash

   cd showcases/can/errorconfinement
   inet -u Cmdenv -c BusOffIsolationAndRecovery
   inet -u Cmdenv -c ErrorPassiveRecovery
   python3 plot_results.py

Sources: :download:`omnetpp.ini <../omnetpp.ini>`,
:download:`CanErrorConfinementShowcase.ned <../CanErrorConfinementShowcase.ned>`,
:download:`plot_results.py <../plot_results.py>`
