FlexRay Dependability and Recovery
==================================

This showcase studies FlexRay dual active-star fault tolerance, single-channel
link omission and frame corruption, controller passive degradation, permanent
clock-loss halting, and star branch isolation on an ordinary target ECU.

Setup
-----

``FlexRayDependabilityShowcase`` connects three dual-channel ECUs across
symmetric ``starA`` and ``starB`` active stars (100 ns forwarding delay and
75 ns branch delays, ``pDelayCompensationA = pDelayCompensationB = 10``, zero
calibrated sync residuals). ECU 2 attaches to both stars through scripted
``FlexRayFaultLink`` elements (``faultLinkA`` and ``faultLinkB``) preserving
identical 75 ns total branch delay.

ECU 0 transmits identified redundant 16 B traffic in static slot 3 on both A
and B every 5 ms with a 5 ms deadline; ECU 2 receives with the ``latestValue``
policy. Target synchronization bounds are configured with
``gMaxWithoutClockCorrectionPassive = 1``,
``gMaxWithoutClockCorrectionFatal = 4``, ``pAllowPassiveToActive = 1``, and
``pAllowHaltDueToClock = true``.

Calibrated Fault Windows
------------------------

With real coldstart completing for ECU 2 at ``40.138 ms``, reference even cycle
``k = 20`` starts at ``100.138 ms``:

- ``Reference``: no fault; all nodes remain active with 100% delivery and
  2.74 ms mean AoI.
- ``ChannelAFault``: ``faultLinkA`` disabled from ``100.130 ms`` to
  ``120.130 ms`` (4 complete cycles); channel B preserves continuous delivery.
- ``RecoverableTargetIsolation``: both ``faultLinkA`` and ``faultLinkB``
  disabled from ``100.130 ms`` to ``120.130 ms``; ECU 2 degrades to
  ``NORMAL_PASSIVE`` at ``110.138 ms`` and automatically recovers to
  ``NORMAL_ACTIVE`` at ``130.138 ms`` (10.008 ms recovery after link restore).
- ``FatalTargetIsolation``: both links disabled from ``100.130 ms`` to
  ``150.130 ms``; ECU 2 enters ``HALT`` at ``140.138 ms`` and does not resume
  even after connectivity returns.
- ``CorruptedRedundantCopy``: ``faultLinkA`` corrupts bit 64 of the slot 3 A
  copy at ``100.205 ms`` (applied at ``100.212175 ms``); ECU 2 rejects the
  frame CRC on A while admitting sequence 20 cleanly on B.
- ``StarBranchIsolation``: ``starB`` branch 2 is disabled from ``100.130 ms`` to
  ``120.130 ms`` in quiescent NIT intervals while channel A maintains delivery.

Run the configurations
----------------------

Run from ``showcases/flexray/dependability``:

.. code-block:: sh

   inet --debug -u Cmdenv -c Reference -r 0
   inet --debug -u Cmdenv -c ChannelAFault -r 0
   inet --debug -u Cmdenv -c RecoverableTargetIsolation -r 0
   inet --debug -u Cmdenv -c FatalTargetIsolation -r 0
   inet --debug -u Cmdenv -c CorruptedRedundantCopy -r 0
   inet --debug -u Cmdenv -c StarBranchIsolation -r 0

Analyze and plot with ``python3 ../analyze.py dependability``.

:download:`Simulation configuration <../omnetpp.ini>`
