Static Slots and Independent Dynamic Channels
=============================================

A static FlexRay frame starts at its configured action point. The time of a
dynamic frame depends on whether earlier slots on its channel are used.
This showcase changes a single transmit buffer and follows the effect on
both channels through delivery to the application.

Setup
-----

Channel A is a passive bus and channel B uses an active star. Both
configurations wake B then A and coldstart the same three controllers.
ECU 0 writes the static slot 3 buffer on A. ECU 1 writes dynamic slot 87 on
both channels. The schedule provides a slot 86 buffer on A for ECU 0 in
every eighth cycle. ``EarlierSlotEmpty`` leaves that buffer empty.
``EarlierSlotOccupied`` enables the periodic writes to that buffer.

.. graphviz::
   :caption: The experiment fills slot 86 on A while leaving the B buffers and static schedule intact.

   digraph slots {
       rankdir=LR;
       node [shape=box];
       static [label="A · Static slot 3"];
       dynamic [label="A · Dynamic slot 86\nEmpty or occupied"];
       later_a [label="A · Dynamic slot 87"];
       empty [label="B · Dynamic slot 86\nEmpty in both runs"];
       later_b [label="B · Dynamic slot 87"];
       static -> dynamic -> later_a;
       empty -> later_b;
       { rank=same; dynamic; empty; }
       { rank=same; later_a; later_b; }
   }

Results
-------

Both copies of slot 87 start together when slot 86 is empty on A and B.
When A carries slot 86, the earlier transmission occupies multiple
minislots. The A copy of slot 87 starts about 27 µs later and reaches ECU 2
about 27 µs later. The start and delivery on B are identical across the two
runs. Slot 3 starts at 74.007401 µs after ECU 0's cycle start in both runs.

.. list-table:: Events in cycle 8 relative to ECU 0's cycle start (µs)
   :header-rows: 1

   * - Configuration
     - Channel
     - Slot 87 starts
     - Slot 87 delivered to ECU 2
   * - ``EarlierSlotEmpty``
     - A
     - 2988.141995
     - 3020.120405
   * - ``EarlierSlotEmpty``
     - B
     - 2988.141995
     - 3020.120405
   * - ``EarlierSlotOccupied``
     - A
     - 3015.139295
     - 3047.120405
   * - ``EarlierSlotOccupied``
     - B
     - 2988.141995
     - 3020.120405

Plot the static and dynamic windows with ``python3 ../analyze.py scheduling``.
The script selects the cycle from ECU 0's ``cycleStarted`` vector. It uses
``frameTransmissionStarted`` on the transmitting PHYs and ``receivedOnA``
and ``receivedOnB`` on ECU 2's host, with frame IDs as the vector values.

Run the configurations
----------------------

Run from ``showcases/flexray/scheduling``.

.. code-block:: sh

   inet --debug -u Cmdenv -c EarlierSlotEmpty -r 0
   inet --debug -u Cmdenv -c EarlierSlotOccupied -r 0

:download:`Simulation configuration <../omnetpp.ini>`.
