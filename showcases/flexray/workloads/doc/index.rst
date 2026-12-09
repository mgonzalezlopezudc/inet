FlexRay Workload Performance Analysis
=====================================

This showcase quantifies end-to-end application latency, deadline misses,
goodput, Age of Information (AoI), controller transmit buffer outcomes, and
directed inbound wire utilization across five controlled experiments on a
symmetric dual active-star topology.

Setup
-----

``FlexRayWorkloadShowcase`` uses three dual-channel ECUs on symmetric 10 Mbit/s
``starA`` and ``starB`` active stars (100 ns forwarding delay, 75 ns branches,
``pDelayCompensationA = pDelayCompensationB = 10``). ``faultLinkA`` on ECU 2's
A branch enables deterministic channel-A omissions, while ``hasStatus = true``
on ECU 2 verifies operational availability across the 50 ms observation window
``[100.138 ms, 150.138 ms)`` (cycles 20–29, 10 full 5 ms communication cycles).

Experiments
-----------

1. **Application-to-slot phase coupling** (``PhaseBefore``, ``PhaseAfter``):
   Identical 5 ms releases shifted by 3 µs across ECU 0's slot 3 assembly instant
   (``100.208 ms`` in cycle 20): releasing 1 µs before assembly yields 0.036 ms
   mean latency and 2.536 ms mean AoI, whereas releasing 2 µs after misses to the
   next cycle (5.033 ms mean latency, 7.533 ms mean AoI, 9/9 eligible misses).
2. **Dynamic slot contention** (``EarlierSlotEmpty``, ``EarlierSlotOccupied``):
   Occupying dynamic slot 86 on A shifts ECU 0's dynamic slot 87 delivery from
   2.964 ms to 3.000 ms and raises inbound ``phyA`` utilization from 1.556% to
   2.096% without hitting ``pLatestTx`` cutoff.
3. **Fast oversampled streams** (``FastContinuous``, ``FastSingleShot``):
   A 1 ms stream mapped to a 5 ms slot overwrites unconsumed versions
   (40 superseded-without-sent outcomes over 10 cycles) and achieves identical
   0.20 logical delivery ratio under both modes.
4. **Sparse undersampled streams** (``SparseContinuous``, ``SparseSingleShot``):
   A 10 ms stream mapped to a 5 ms slot leaves intervening odd slots unpopulated.
   ``SparseSingleShot`` clears the buffer (``singleShotConsumed``), emits zero
   ``snapshotSelected`` events, transmits a 25.4 µs static null frame visible on
   the wire (1.524% ``phyA`` utilization), and produces zero application events in
   intervening cycles, while ``SparseContinuous`` re-sends the stale value and
   increments ``equalSequenceSuppressed``.
5. **Single-channel vs redundant AB under omission** (``AOnly``, ``RedundantAB``,
   ``AOnlyFault``, ``RedundantABFault``):
   Disabling ``faultLinkA`` for cycles 20–23 drops ``AOnlyFault`` to 0.60
   delivery ratio and 7.536 ms mean AoI, whereas ``RedundantABFault`` preserves
   1.00 delivery ratio and 2.536 ms mean AoI via channel B (with ``phyB`` moving
   from its 1.016% key-slot baseline in ``AOnly`` to 1.524% in ``RedundantAB``).

Run the configurations
----------------------

Run from ``showcases/flexray/workloads``:

.. code-block:: sh

   for c in PhaseBefore PhaseAfter EarlierSlotEmpty EarlierSlotOccupied \
            FastContinuous FastSingleShot SparseContinuous SparseSingleShot \
            AOnly RedundantAB AOnlyFault RedundantABFault; do
       inet --debug -u Cmdenv -c "$c" -r 0
   done

Analyze and plot with ``python3 ../analyze.py workloads``.

:download:`Simulation configuration <../omnetpp.ini>`
