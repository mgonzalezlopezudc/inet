# Maritime hosted regression pilot

The [consolidation cost measurements](maritime-consolidation.md#s51--regression-cost) motivated a single release job for the existing navigation and cooperation selectors. The job checks 265 simulations through ten behavioral checkers and uses four workers with a ten-minute execution budget after the build.

The [pilot workflow](../../.github/workflows/maritime-regression-pilot.yml) reuses the repository's Linux package, OMNeT++ and INET build procedures, including their feature-enabled build and cache restore. It installs NumPy in a separate Python environment. The study command runs under GNU `timeout` and `time`, and the evidence upload runs even if a study fails. The time report includes elapsed time and maximum individual process RSS. The full job has a 60-minute timeout, including dependency installation, compilation and artifact upload. These budgets are initial pilot choices and require hosted measurement.

The first hosted invocation uses a push to the dedicated `maritime-regression-pilot` branch on the fork. This permits testing the new workflow before it exists on the default branch. The workflow also declares manual dispatch. The existing required checks and aggregate test selections are unchanged.

## Verification

YAML parsing and shell syntax checks passed locally. The actual hosted run and local repetition are tracked below as they complete.
