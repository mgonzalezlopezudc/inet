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
outage, motion still advances the estimate. The outage bar covers the whole
run, including recovery.

A bad range can be worse than silence. With injected outliers, rejecting observations
inconsistent with the prediction gave 0.655 m versus 6.767 m without rejection. That
comparison depends on the assumed noise and bias model.

.. figure:: fusion-outage.svg
   :width: 100%
   :alt: Position error and twice the filter uncertainty rise while the anchors are off and fall after ranging resumes.

   ``Outage``, seed 0. The dashed curve shows twice the square root of
   the sum of the three position variances. It describes the filter's
   uncertainty and does not guarantee a bound on the actual error.

Across the three seeds, position RMSE during the interruption alone
was about 0.89 m, compared with 0.70 m over the full run. The latter
includes the recovery after 24 s.

Run one configuration
---------------------

Follow the :ref:`maritime setup instructions <maritime-study-setup>`.
From the INET root, run ``Fused`` for seeds 0, 1 and 2.
The subshell prints the results directory and leaves you at the root.

.. code-block:: bash

   (
       cd showcases/underwaterranging || exit 1
       results=$(mktemp -d) || exit 1
       echo "$results"
       inet --release -u Cmdenv -f fusion.ini -c Fused \
           -r 0..2 --result-dir="$results"
   )

Reproduce the comparison
------------------------

Compare ``DeadReckoning`` with ``Fused`` for the combined effect of depth
and ranges. For each run, take the square root of the mean squared 3D
distance between estimate and truth over 40 s. Average those three RMSEs
for the bars. ``outage_rmse`` uses only samples from 12 s up to 24 s,
excluding 24 s.

Run the :ref:`complete navigation suite <maritime-study-results>`
once. To repeat just this analysis on its 36 saved runs, use the same
shell at the INET root.

.. code-block:: bash

   python3 showcases/underwaterranging/check_fusion.py \
       "$campaign/results/fusion/fusion"

The measurements are also in ``$campaign/results/fusion/checker.log``.
Inspect the :download:`fusion.ini <../fusion.ini>` configuration and
:download:`check_fusion.py <../check_fusion.py>` in
``showcases/underwaterranging``. The
:download:`experiment notes <../FUSION.md>` give the full set of cases.
See the :download:`diagnostic plots <figures/fusion-results.svg>` for additional measurements.

Redraw the time series
~~~~~~~~~~~~~~~~~~~~~~

With Matplotlib installed, run this from the same shell. The SVG goes
into ``$campaign/results``.

.. code-block:: bash

   PYTHONPATH=showcases/underwaterranging python3 - "$campaign/results" <<'PY'
   from pathlib import Path
   import sys
   import matplotlib.pyplot as plt
   from check_fusion import evaluate

   root = Path(sys.argv[1])
   _, traces = evaluate(root / "fusion/fusion")
   t, error, sigma, *_ = traces["Outage", 0]
   plt.style.use("showcases/maritime/figures.mplstyle")
   plt.rcParams["svg.hashsalt"] = "maritime"
   fig, ax = plt.subplots(figsize=(8, 3.6), layout="constrained")
   ax.plot(t, error, lw=2, label="3D error")
   ax.plot(t, 2*sigma, "--", lw=2, label="Twice the uncertainty")
   for x in (12, 24):
       ax.axvline(x, color="#ad501d", ls=":")
   ax.text(18, 3.2, "Anchors off", ha="center", color="#ad501d")
   ax.set(xlabel="Time (s)", ylabel="Distance (m)", xlim=(0, 40), ylim=(0, 6))
   ax.legend(frameon=False)
   ax.grid(axis="y", alpha=0.5)
   fig.savefig(root / "fusion-outage.svg", metadata={"Date": None})
   PY
   sed -i 's/[[:blank:]]*$//' "$campaign/results/fusion-outage.svg"

Continue with :doc:`adaptive-ranging`.
