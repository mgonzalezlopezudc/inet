How long should a vehicle charge?
=================================

Can a shorter charge still leave enough energy to return? Adaptive
charging saved about one second in the nominal mission. A two-second cap prevented
completion.

.. figure:: dock-scenario.svg
   :width: 100%
   :alt: The vehicle reserves a berth before heading to the survey point.

   The diagram shows the charging decision on the survey route. Schematic, not to scale.

How it works
------------

The controller compares the estimated mission requirement with available energy. It
converts the deficit into charging time and limits it by the remaining reservation,
leaving time to clear the berth. At 8 W, 4.967 s supplies about 39.74 J.

What changed
------------

.. figure:: adaptive-reliable-dock-comparison.svg
   :width: 100%
   :alt: Energy received at the berth (J), AdaptiveFixed 48.000, AdaptiveCharge 39.737, AdaptivePartial 16.000.

   One deterministic scenario per configuration. Each bar shows run 0.

The six-second AdaptiveFixed baseline finishes at 32.855 s.
AdaptiveCharge finishes at 31.822 s. AdaptivePartial accepts the limited charge but
cannot fund the mission. Less time at the dock is useful only if the return remains
feasible.

A separate lost-grant pair tests retries. ReliableGrantOff receives no energy and the
reservation expires at 20.5 s. ReliableGrantOn receives 15 J and completes at 14.355
s. The station becomes free at 14.559 s when the release arrives. Retries are bounded
and can still fail.

Run one configuration
---------------------

Follow the :ref:`maritime setup instructions <maritime-study-setup>`.
From the INET root, run ``AdaptiveCharge`` once (run 0).
The subshell prints the results directory and leaves you at the root.

.. code-block:: bash

   (
       cd showcases/maritimecooperation || exit 1
       results=$(mktemp -d) || exit 1
       echo "$results"
       inet --release -u Cmdenv -f adaptive-reliable-dock.ini -c AdaptiveCharge \
           -r 0 --result-dir="$results"
   )

Reproduce the comparison
------------------------

Compare ``AdaptiveFixed``, ``AdaptiveCharge`` and ``AdaptivePartial``.
The bars integrate charging power over the permitted interval before
subtracting any consumption. An empty completion list means the survey
did not finish. Use ``ReliableGrantOff`` and ``ReliableGrantOn`` for
retries. The complete check includes the rounding cases.

Run the :ref:`complete cooperation suite <maritime-study-results>`
once. To repeat just this analysis on its 26 saved runs, use the same
shell at the INET root.

.. code-block:: bash

   python3 showcases/maritimecooperation/check_adaptive_reliable_dock.py --complete \
       "$campaign/results/adaptive-dock/combined"

The measurements are also in ``$campaign/results/adaptive-dock/checker.log``.
Inspect the :download:`adaptive-reliable-dock.ini <../adaptive-reliable-dock.ini>` and
:download:`adaptive-rounding.ini <../adaptive-rounding.ini>` configurations and
:download:`check_adaptive_reliable_dock.py <../check_adaptive_reliable_dock.py>` in
``showcases/maritimecooperation``. The
:download:`experiment notes <../ADAPTIVE-RELIABLE-DOCK.md>` give the full set of cases.
See the :download:`diagnostic plots <adaptive-reliable-dock.png>` for additional measurements.

Continue with :doc:`../../maritime/energy`.
