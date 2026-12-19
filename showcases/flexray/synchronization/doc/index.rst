Keeping FlexRay Cycles Aligned
==============================

Each FlexRay ECU schedules slots on its local oscillator. A relative drift
of 200 ppm would separate two free-running clocks by about 1 µs per nominal
5 ms communication cycle. This study measures how closely the controllers
stay aligned when they receive synchronization frames from each other.

Setup
-----

Both configurations run the same passive bus and schedule for 240 ms.
``NominalClocks`` uses three nominal oscillators. ``OscillatorDrift`` uses
offsets of −100 ppm, +100 ppm, and 0 ppm. The two coldstarters keep emitting
sync frames in their key slots after startup. All receiving controllers
compare qualifying frame arrival times to their expected arrival times.
The offset term adjusts the end of the odd cycle. Measurements paired
across even and odd cycles also adjust the rate of subsequent cycles.

.. figure:: ../../wakeup/doc/figures/passive-bus.png
   :align: center
   :alt: Qtenv canvas showing two coldstarters and a third ECU connected through three passive taps on A.

   Both oscillator configurations use the same passive bus and exchange
   synchronization frames between ECU 0 and ECU 1 on A.

For each cycle count, subtract the earliest of the three ``cycleStarted``
timestamps from the latest. Use the same 16 consecutive cycle counts
(24–39) in both runs. By cycle 24 the third ECU has had 16 cycles to settle
after reaching normal active in cycle 8.

Results
-------

.. figure:: media/synchronization.png
   :align: center
   :alt: Cycle-start spread over cycles 24 through 39. The nominal curve stays at 0.025 microseconds. The drifting case alternates between about 0.136 and 0.237 microseconds.

   The two traces show the spread across all three ECUs at each cycle start.
   With drift, the spread alternates between even and odd cycles and remains
   below 0.237 µs in this window.

.. list-table:: Phase spread across ECUs in cycles 24–39
   :header-rows: 1

   * - Configuration
     - Oscillator drift by ECU (ppm)
     - Minimum spread (µs)
     - Maximum spread (µs)
   * - ``NominalClocks``
     - 0, 0, 0
     - 0.025000
     - 0.025000
   * - ``OscillatorDrift``
     - −100, +100, 0
     - 0.135618
     - 0.236968

The drifting cluster stays within about 0.237 µs in this observation window.
For scale, free-running clocks starting together would separate by about
15 µs over the 15 intervals between those 16 samples. The free-running
number is a calculation from the configured relative drift. Plot the
measured spreads by cycle with ``python3 ../analyze.py synchronization``.

Run the configurations
----------------------

Run from ``showcases/flexray/synchronization``.

.. code-block:: sh

   inet --debug -u Cmdenv -c NominalClocks -r 0
   inet --debug -u Cmdenv -c OscillatorDrift -r 0

Scripted runtime drift steps
----------------------------

Three additional configurations extend ``NominalClocks`` with ``ScenarioManager``
to inject calibrated oscillator frequency steps during network idle time (NIT)
after 100 ms:

- ``NominalReference`` runs an inert script across nominal oscillators.
- ``FrequencyStep`` steps ECU 0 to ``+100 ppm`` at ``107.034 ms`` (cycle 16 NIT).
- ``TemporaryFrequencyStep`` steps ECU 0 to ``+100 ppm`` at ``107.034 ms`` and
  restores ``0 ppm`` at ``127.034 ms`` (cycle 20 NIT).

Both step timestamps fall inside quiescent NIT windows without overlapping wire
activity on ECU 0's PHY. Plot the step response with
``python3 ../analyze.py synchronization-steps``:

.. code-block:: sh

   inet --debug -u Cmdenv -c NominalReference -r 0
   inet --debug -u Cmdenv -c FrequencyStep -r 0
   inet --debug -u Cmdenv -c TemporaryFrequencyStep -r 0

:download:`Simulation configuration <../omnetpp.ini>`.
