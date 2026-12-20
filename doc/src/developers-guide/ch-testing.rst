.. _dg:cha:testing:

Testing
=======

INET contains a comprehensive test suite. The test suite can be found under the
:file:`tests` folder. Testing is usually done from the command line after setting
up the environment with:

.. code-block:: shell

   $ cd ~/workspace/omnetpp
   $ . setenv
   $ cd ~/workspace/inet
   $ . setenv

Regression Testing
------------------

The most often used tests are the so-called fingerprint tests, which are generally
useful for regression testing. Fingerprint tests are a low-cost but effective tool
for regression testing of simulation models during development. For more details
on fingerprint testing, please refer to the `OMNeT++ manual
<https://omnetpp.org/doc/omnetpp/manual/#sec:testing:fingerprint-tests>`__.

The INET fingerprint baseline is the JSON file :file:`tests/fingerprint/store.json`.
Each entry of the file describes one fingerprint of one simulation run: the working
directory, the ini file, the config, the run number, the simulation time limit, the
fingerprint ingredients, the expected fingerprint and the expected test result. The
store holds a run-0 fingerprint of the ingredients ``tplx``, ``~tNl`` and ``~tND``
for each concrete config that can run without user input, and some more runs.

The fingerprint tests run with the :command:`opp_run_fingerprint_tests` command of
`opp_repl <https://github.com/omnetpp/opp_repl>`__. Set up the OMNeT++ and INET
environment first. Then run all fingerprint tests from the INET root:

.. code-block:: shell

   $ cd $INET_ROOT
   $ opp_run_fingerprint_tests

The opp_repl commands find INET's project description, the file :file:`inet.opp` in
the INET root, without an option: they look for ``*.opp`` files in the current folder
and then in its parent folders. So the commands of this chapter work in each folder
of the INET tree. In a subfolder, a command without a filter tests only that
subfolder. Outside the INET tree, add ``--load $INET_ROOT -p inet``. The description
sets the store, the
ingredients that CI checks (``tplx``, ``~tNl`` and ``~tND``) and a CPU time limit of
600s for each simulation. The command shows its options with ``-h``.

Running all INET fingerprint tests takes several minutes even on a modern
computer. The command runs the simulations in parallel on all CPUs.

The simplest way to make the tests run faster is to run only a subset of all
fingerprint tests. The ``-f`` option takes a regular expression that must match the
working directory, the ini file or the config. The ``-w``, ``-i`` and ``-c`` options
filter on one of them only.

Another less commonly used technique is running the fingerprint tests in release
mode. One disadvantage of release mode is that certain assertions, which are
conditionally compiled, are not checked. The default mode is debug.

For example, the following command runs all wireless tests in release mode:

.. code-block:: shell

   $ opp_run_fingerprint_tests -m release -f wireless

While the tests are running, the command prints a line for each simulation. The
test result of each fingerprint is PASS, FAIL or ERROR, and a FAIL line shows the
calculated and the correct value:

.. code-block:: shell

   examples/bgpv4/BgpAndOspfSimple -c config1 for 100s PASS
   examples/bgpv4/BgpCompleteTest -c config1 for 100s FAIL (unexpected) (Fingerprint mismatch) calculated 1234-abcd/tplx (correct 5678-ef01/tplx)

When testing is finished, the command prints a summary of the results. Its exit code
is 0 only if each result is the expected one.

To accept new fingerprints, run the update command with the same filter:

.. code-block:: shell

   $ opp_update_fingerprint_test_results -f wireless

The update runs each stored run at its stored limit, and writes the new values into
the store. It reports KEEP, UPDATE or INSERT for each simulation, and
:command:`git diff tests/fingerprint/store.json` shows the changed values. A new
config gets its run-0 fingerprints with ``--no-stored-only``, for example
``opp_update_fingerprint_test_results --no-stored-only -c '^MyConfig$' -r 0``.
The new entries take the ``sim-time-limit`` of the ini file.

Usually, when a simulation model is being developed, the fingerprint tests should
be run every now and then to make sure there are no regressions (i.e. all tests
run with the expected result). How often tests should be run depends on the kind
of development; tests may be run from several times a day to a few times a week.

For example, if a completely new simulation model is developed with new examples,
then the new fingerprint tests can be run as late as when the first version is
pushed into the repository. In contrast, during an extensive model refactoring,
it's advisable to run the affected tests more often (e.g. after each small step).
Running the tests more often helps avoid getting into a situation where it's
difficult to tell if the new fingerprints are acceptable or not.

In any case, certain correct changes in the simulation model break fingerprint
tests. When this happens, there are two ways to validate the changes:

-  One is when the changes are further divided until the smallest set of changes
   is found, which still break fingerprints. In this case, this set is carefully
   reviewed (potentially by multiple people), and if it is found to be correct,
   then the fingerprint changes are simply accepted.

-  The other is to actually change the fingerprint calculation in a way that
   ignores the effects of the set of changes. To this end, you can change the
   fingerprint ingredients, use filtering, or change the fingerprint calculation
   algorithm in C++. These options are covered in the OMNeT++ manual.
   
   With this method, record the fingerprints with the modified calculation before you
   apply the changes, and check them after you apply the changes. These values are
   temporary: restore the store with :command:`git checkout tests/fingerprint/store.json`
   before you record the real values. This method is often time-consuming but may be
   worth the effort for complex changes because it allows having far greater confidence
   in correctness.

For a simple example, a timing change that neither changes the order of events
nor where the events happen can be easily validated by removing time from the
ingredients (default is tplx). Before the change, record ``plx`` fingerprints for
the affected runs. After the change, check them:

.. code-block:: shell

   $ opp_update_fingerprint_test_results --no-stored-only -f <filter> -r 0 --ingredients plx
   $ opp_run_fingerprint_tests -f <filter> --ingredients plx

Another common example is when a submodule is renamed. Since the default fingerprint
ingredients contain the full module path of all events, this change will break
fingerprint tests. If the module is not optional or not accessed by other modules
using its name, then removing the module path from the fingerprint ingredients
(i.e., using tlx) can be used to validate this change.

For a more complicated example, when the IEEE 802.11 MAC (very complex) model is
refactored to a large extent, then it's really difficult to validate the changes.
If despite the changes, the model is expected to keep its external behavior, then
running the fingerprint tests can be used to prove this to some extent. The easy
way to do this is to actually ignore all events executed by the old and the new
IEEE 802.11 MAC models. Give the module filter to both the update before the change
and the test after the change. ``--append-args`` passes the rest of the line to
``opp_run``, so it must be the last option:

.. code-block:: shell

   # please note the quoting uses both ' and " in the right order
   $ opp_update_fingerprint_test_results -f <filter> --append-args --fingerprint-modules='"not(fullPath(**.wlan[*].mac.**))"'
   $ opp_run_fingerprint_tests -f <filter> --append-args --fingerprint-modules='"not(fullPath(**.wlan[*].mac.**))"'

INET uses continuous integration on Github. Fingerprint and other tests are run
automatically for changes on the master and integration branches. Moreover, all
submitted pull requests are automatically tested the same way. The result of the
test suite is clearly marked on the pull request with a check mark or a red cross.

In general, contributors are expected to take care of not breaking the fingerprint
tests. In the case of a necessary fingerprint change, update the store in the commit
that makes the change, and say in the commit message which behavior changes.

INET Fingerprint Ingredients
~~~~~~~~~~~~~~~~~~~~~~~~~~~~

In addition to the standard OMNeT++ fingerprint ingredients (covered in the
`OMNeT++ manual <https://omnetpp.org/doc/omnetpp/manual/#sec:testing:fingerprint-tests>`__),
INET provides 5 additional fingerprint ingredients that offer additional control
over what aspects of network simulation are considered significant for reproducibility
testing.

These ingredients are handled by the ``inet::FingerprintCalculator`` class. The
fingerprint test commands automatically add the corresponding ``--fingerprintcalculator-class``
option to the simulation command lines of each ingredient string with ``~``.

**Filter Ingredients (Exclusion Filters)**

These ingredients act as filters that remove certain events from fingerprint calculation
entirely, before other ingredients are processed:

``~`` (NETWORK_COMMUNICATION_FILTER)
   Excludes intra-node communication from fingerprint calculation. When enabled,
   only includes packet arrival events that cross network node boundaries (where
   sender node and arrival node are different); all other events are excluded
   from the fingerprint. This focuses fingerprinting on actual network
   communication rather than internal node processing.

``U`` (PACKET_UPDATE_FILTER)
   Excludes packet update arrival events from fingerprint calculation, all other
   events are unaffected. When enabled, filters out packets that are marked as
   "transmission update" packets. This causes packet transmission updates such
   as truncations to be ignored. Packets will only be taken into account with
   their originally intended content, regardless of what was actually
   transmitted. This flag is formally independent of the '~' flag, but in
   practice it only makes sense together with it.

**Path Information Ingredients**

These ingredients add path information to the fingerprint hash for packet arrival events:

``N`` (NETWORK_NODE_PATH)
   For packet arrival events, includes the full path of both sender and arrival
   network nodes in the fingerprint. Ignores non-packet events and all events
   that happen outside network nodes. Makes the fingerprint sensitive to which
   specific network nodes are involved in communication. For each packet arrival
   event, adds the full path of the containing network node for both the sender
   and arrival modules, even inside the same network node. This is mostly useful when
   used together with the `~` ingredient.

``I`` (NETWORK_INTERFACE_PATH)
   For packet arrival events, includes the full interface path of both sender
   and arrival network interfaces in the fingerprint. Ignores non-packet events
   and all events that happen outside network interfaces. Makes the fingerprint
   sensitive to which specific network interfaces are used for communication.
   For each packet arrival event, adds the interface full path of the containing
   NIC modules, even inside the same network interface. This is mostly useful when
   used together with the `~` ingredient.

**Content Ingredient**

``D`` (PACKET_DATA)
   Includes the actual packet data in the fingerprint. For packet arrival events
   with non-zero length, adds the raw packet content to the hash. This makes the
   fingerprint sensitive to actual packet content, not just packet structure or
   timing. Note that this ingredient requires packet serialization, so it will
   not work for simulations that contain protocol headers, payload, etc. that
   have no serializer implemented.

**Usage Notes**

- Filter ingredients (``~`` and ``U``) work as exclusion filters and are processed
  before other ingredients
- Path and content ingredients (``N``, ``I``, ``D``) only apply to packet arrival events

Maritime Study Testing
----------------------

The maritime regression suite combines native INET tests with checks of complete
simulation experiments. An experiment may contain several configurations and
repetitions with different random seeds. Its checker can inspect individual runs
and evaluate relationships between their results.

The suite uses the same INET models, OMNeT++ configuration files, simulator and
scalar and vector result files as ordinary INET tests. The Python scripts in
:file:`tests/maritime` organize the experiments and invoke the domain-specific
checkers in the maritime showcases.

Comparison with INET Test Categories
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

.. list-table::
   :header-rows: 1
   :widths: 23 37 40

   * - INET test category
     - Established infrastructure
     - Maritime study coverage
   * - Unit, module and protocol
     - Native test fixtures assert computations, component behavior and
       interactions between protocol peers.
     - The maritime ``native`` selector invokes the existing native runners for
       selected test families.
   * - Fingerprint
     - Compare hashes of selected simulation ingredients with stored expectations.
     - Saved study comparisons check recorded scalar and vector results, including
       ordered timestamps and values, across matched runs.
   * - Statistical
     - Compare recorded statistics with a baseline, typically for run 0.
     - Study checkers can evaluate relationships across configurations and seeds.
       Separate research experiments estimate effects and uncertainty.
   * - Chart
     - Compare generated chart output with reference charts.
     - Study checkers inspect the underlying numerical results. Use the existing
       chart tests when chart output itself is the subject of verification.
   * - Validation
     - Compare modeled behavior with an analytical or external reference.
     - Some maritime research experiments use independent analytical and external
       model comparisons.
   * - Speed
     - Measure simulation execution cost.
     - Maritime benchmarks and scaling experiments record elapsed time,
       memory use and simulation outcomes for specified workloads.

The categories provide complementary evidence. For example, a fingerprint can
detect a changed event trajectory, while a study checker can identify a changed
mission outcome. Equality of recorded vectors covers the recorded samples.
Physical accuracy requires an appropriate analytical or empirical reference.

Example: Underwater Position Estimation
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The fusion study in :file:`showcases/underwaterranging/fusion.ini` compares
position estimates obtained from dead reckoning, motion and depth measurements,
and acoustic ranging with sensor fusion. It also exercises stale measurements,
outliers, clock drift and a temporary ranging outage. The study contains 12
configurations with three repetitions each.

OMNeT++ executes the 36 runs and records the estimated and true positions,
accepted and discarded measurements, and other state observations. The Python
checker :file:`showcases/underwaterranging/check_fusion.py` reconstructs the
estimation error and checks the expected relationships. For each seed, the
fused estimate must have a lower root mean square position error than both
the dead reckoning and motion/depth alternatives. Stale measurements must be
discarded, and the outlier-gated configuration must have lower outage error
than its ungated counterpart. These are assertions about the configured
synthetic experiments. The result can remain acceptable after an intentional
model improvement changes its individual samples.

Running and Comparing Studies
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

After loading the OMNeT++ and INET environments and building the release
library with the required maritime features, run from the INET root:

.. code-block:: shell

   python3 tests/maritime/maritime.py navigation cooperation --mode release --jobs 4 --output /tmp/maritime-release

The navigation suite covers fusion, adaptive ranging, waypoint guidance and
anchor selection (171 runs). The cooperation suite covers cooperative tasks,
observations, formation, docking, energy and fleet coordination (94 runs).
The two selectors together execute ten behavioral checkers. They are opt-in
and have their own GitHub Actions pilot workflow.

The campaign runner asks OMNeT++ to expand the configurations into individual
runs, executes them in private working directories, and collects logs, results
and auxiliary exports. It records planned and completed runs, seeds, effective
configuration, input digests, build mode, library digest and revision. Before
invoking a study checker, it verifies the expected run membership.

To compare debug and release results, build the debug library at the same
revision with the same enabled features and repeat the command using
``--mode debug --output /tmp/maritime-debug``. Then run:

.. code-block:: shell

   python3 tests/maritime/maritime.py compare --kind modes /tmp/maritime-release /tmp/maritime-debug

The offline comparison verifies compatible workloads and build provenance,
replays the behavioral checkers and compares recorded scalar and statistic
rows and vector series. The navigation comparison also checks relative order
of recorded acoustic requests and transmission starts at shared timestamps.
The same comparison mechanism supports saved parent-release references for
behavior-preserving refactoring. See :file:`tests/maritime/README.md` for the
complete commands and selection rules and :file:`tests/maritime/research.md`
for the research methods and interpretation of metrics.

Infrastructure and Domain Responsibilities
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

The maritime implementation and the existing INET runners both select and run
simulations, collect results and report test outcomes. The maritime scripts
add campaign-level completeness checks, private working directories for
relative exports, detailed workload provenance, and offline comparison of
matched recorded trajectories. These operations are potentially useful for
other INET domains as well.

The reusable execution and comparison logic currently lives in
:file:`tests/maritime/campaign.py`, :file:`tests/maritime/execution.py` and
:file:`tests/maritime/evidence.py`. The study group definitions and dispatch
live in :file:`tests/maritime/maritime.py`. Generalizing this infrastructure
into the common test tools would require preserving their existing selection,
configuration and baseline contracts. Maritime scenario definitions,
scientific acceptance criteria, metric interpretation and domain-specific
checkers would remain with the corresponding models and showcases. Such an
integration is a possible future development.

Code Coverage
-------------

A coverage report shows which lines, functions and branches of :file:`src/inet` the
tests execute. The report leaves out the message files that :command:`opp_msgc`
generates and the third-party code (the lwIP stack and :file:`src/3rdparty`).

The GitHub workflow *Test: coverage* runs once a week on master, on Sunday. It does
not run on each push or on pull requests. It builds OMNeT++ and INET in coverage mode,
runs the fingerprint tests and the unit, module, packet, queueing and protocol tests,
and makes one report of all of them. The report of the latest weekly run is at
`inet-framework.github.io/coverage <https://inet-framework.github.io/coverage/>`__.
The `coverage repository <https://github.com/inet-framework/coverage>`__ keeps one
summary line for each weekly report, so the history shows how the coverage changes.

To see the coverage of a branch, start the workflow by hand on that branch: on the
*Actions* page of the repository, select *Test: coverage*, then *Run workflow*. When
the run ends, download its ``coverage-report`` artifact. Its :file:`html` folder
holds the report, and its :file:`summary.md` the totals.

A local report needs Clang, the ``llvm-profdata`` and ``llvm-cov`` tools of the same
LLVM version as the compiler (for example the ``llvm-18`` package for Clang 18), and
``genhtml`` from the ``lcov`` package for the HTML. Build OMNeT++ and INET in
coverage mode, run some tests in coverage mode, export their coverage, and make the
report:

.. code-block:: shell

   $ cd ~/workspace/omnetpp && make MODE=coverage base
   $ cd ~/workspace/inet && make MODE=coverage
   $ opp_run_module_tests -m coverage -f Ipv4
   $ opp_export_coverage -t module -o module.lcov
   $ opp_coverage_report module.lcov -o coverage-report --html

Each test process of a coverage build adds its profile to the folder
:file:`coverage/profiles` in the INET root. :command:`opp_export_coverage` merges the
profiles of that folder, so delete the folder before you start a new set of tests,
and after a rebuild. :command:`opp_coverage_report` can merge several exports, for
example one for each test kind, and then gives the coverage of each kind too. The
`coverage guide of opp_repl <https://github.com/omnetpp/opp_repl/blob/main/doc/coverage.md>`__
describes all options.

Coverage shows that a test executes some code. It does not show that the test checks
the result of that code. Some code has no coverage in CI, because CI cannot execute
it: for example, emulation needs real network interfaces, and most visualizers need
Qtenv.
