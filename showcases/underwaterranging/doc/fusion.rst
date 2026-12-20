Fusing motion, depth and acoustic ranges
========================================

How much drift can a moving autonomous underwater vehicle (AUV) remove with
intermittent acoustic fixes? Over 40 s, adding range and pressure observations to
displacement estimates cut the mean 3D error from 5.995 to 0.475 m, measured as root
mean square error (RMSE).

.. figure:: survey-scenario.svg
   :width: 100%
   :alt: The vehicle ranges to three shallow anchors and a deeper fourth anchor.

   The vehicle ranges to three shallow anchors and a deeper fourth anchor. Schematic, not to scale.

How it works
------------

Three anchors sit 5 m below the surface and one sits at 35 m. The vehicle measures
round-trip travel time to one anchor at a time. A seven-state extended Kalman filter
predicts position from displacement, estimates three velocity biases and a common
range bias, then corrects the prediction using depth and individual ranges.

What changed
------------

.. figure:: fusion-comparison.svg
   :width: 100%
   :alt: Mean position RMSE (m), DeadReckoning 5.995, MotionDepth 5.386, RangeDepth 1.262, Fused 0.475, Outage 0.700.

   Three runs per configuration, using seeds 0, 1 and 2. Values are means of the per-run results.

Depth alone leaves horizontal drift largely unchecked. During the 12–24 s ranging
outage, motion still advances the estimate. The plotted outage value covers the whole
run, including recovery.

A bad range can be worse than silence. With injected outliers, rejecting observations
inconsistent with the prediction gave 0.655 m versus 6.767 m without rejection. That
comparison depends on the assumed noise and bias model.

Reproduce the comparison
------------------------

Follow the :doc:`maritime setup instructions <../../maritime/index>`.
From the INET root, run ``Fused`` and keep the printed results path.

.. code-block:: shell

   cd showcases/underwaterranging
   results=$(mktemp -d)
   echo "$results"
   inet --release -u Cmdenv -f fusion.ini -c Fused \
       -r 0..2 --result-dir="$results"

For the full comparison, run the ``navigation`` campaign from the
repository root. See the :download:`experiment notes <../FUSION.md>` for
model settings and checker details, and the :download:`diagnostic plots <figures/fusion-results.svg>`
for the other measurements.

Continue with :doc:`adaptive-ranging`.
