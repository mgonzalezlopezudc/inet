# INET-Maritime documentation and dissemination roadmap

**Revision 3 · 21 December 2026**

**C1–C6 implemented locally.** Next, use the guide examples and saved controls to teach the autonomous survey in C7. The C identifiers describe work units and proposed commit boundaries, independent of Git commit status.

| Completed work | Verification on 20–21 December |
|---|---|
| C1 · Contact capacity and freshness | Five Step4 windows reproduced the table below. Direct calculation checks covered 20,000 duration and pacing combinations and all three freshness boundaries. Firefox matched the exported interval at 0.5, 0.7 and 1.2 s pacing. |
| C2 · Store-and-forward terminology | The 8 s cutoff changed accepted records from three to two while submissions stayed at three. Three more Step4 runs confirmed rejection at the first record’s exact age (9.0010116 s) and 1 ns below it, and acceptance 1 ns above it. The literal OSG legend remains visible. |
| C3 · Replay captions | Verified a single adjacent caption and identical video bytes for 48 recordings on 44 pages. Checked playback in Firefox for IntegratedVdes and DbrLive. |
| C4 · Saved controls | The tutorial and integration suites passed 26 runs. The printed commands separately completed 10 tutorial runs and 19 lab runs, including the two headless 3D comparisons and both Lab 2 charts. Interactive Qtenv viewing was outside these checks. |
| C5 · Choosing a navigation or cooperation model | The five runs printed in the User’s Guide reproduced first waypoint acceptance at 14.00 and 12.75 s and final battery energies of 40, 25 and 31.435 J. |
| C6 · Tracing decisions | All 10 study checkers passed across 171 navigation and 94 cooperation runs in release mode. Averaged over three seeds, deferring an unavailable anchor reduced failures from six to three while position RMSE rose from 0.615 to 0.658 m. A lost confirmation left the berth occupied without charging the vehicle. |

## Starting point and scope

The review covered the working tree at `51e0eb0922`, including local documentation and figure edits. The [landing page](../../showcases/maritime/index.rst), five demonstration guides and eleven research pages already exist locally. Several are untracked. Before integrating changes, ensure the pages and their assets are present in the intended parent revision. Preserve unrelated work. The [platform consolidation record](../evidence/maritime-consolidation.md) describes the existing simulation infrastructure.

The review sampled 93 rendered pages and found no missing local files among 835 references. That check did not establish that captions rendered, that fragments resolved or that numerical predictions matched the simulator. The checks below target those gaps.

| Reader | Where the answer belongs | Evidence to link |
|---|---|---|
| Choosing a model | User’s Guide | Assumptions, alternatives and a working configuration |
| Changing a model | Developer’s Guide | Implementation owner, event sequence and behavioral checker |
| Learning by doing | Tutorials | Runnable steps, saved controls and expected measurements |
| Evaluating a result | Showcases | Inputs, observations, interpretation and limitations |

Keep the existing simulations, default parameters, recorded expectations and site tooling. The only intended calculation change is in the browser. No protocol behavior changes, so protocol repair tests and a separate protocol reviewer document do not apply. This plan covers local documentation and verification. External publication is separate.

## First delivery — P1 to P4

Each C entry is one proposed commit, in delivery order. Dependencies identify content that must already exist. Check each change against its immediate parent. The priorities retain the numbering from the review. P4 precedes P2 and P3 in execution because overwritten results prevent readers from checking the existing examples. C3 and C5 can proceed independently.

### C1 · P1 · Correct contact capacity and freshness in the guide and explorer

**Depends on** nothing. Update the [bundle guide](../../doc/src/users-guide/ch-bundles.rst) and [Physics Explorer](../../tutorials/maritime/doc/explorer.rst) together so they give the same answer.

[BundleUdpCla](../../src/inet/applications/dtn/BundleUdpCla.cc) can submit at contact opening and excludes the closing instant. With bundles ready, no preceding pacing restriction and a single static contact, the maximum number of submissions is `ceil((close − open) / pacing)`. The published floor formula undercounts nonintegral intervals. The Explorer currently rounds the exported pass to whole seconds but calculates capacity from the unrounded pass. Derive the displayed count from the exported contact bounds and pacing. Use integer tenths of a second for the current controls so that an exact multiple cannot gain a submission through floating-point rounding. Label the result as an upper bound on submissions. A ready queue, eligibility, prior submissions and link delivery affect actual outcomes.

The [shore sink](../../src/inet/applications/maritimedtn/MarineDtnObservationSink.cc) expires a record when its age reaches the configured limit. Show whether the gap alone exhausts the age budget. Explain that queueing and onward delivery can consume the remaining time. Remove the unconditional survival claim.

**Verify** with the observed Step4 cases below. Start with three queued records, opening at 10 s and pacing of 1 s. Use a fresh result directory per close time. Exercise the arithmetic directly with these short intervals, which the orbital sliders cannot select. Test age limits below, equal to and above a fixed gap directly. The age slider moves in 60 s increments, so exact equality is generally inaccessible through the orbit controls. Keep the arithmetic local to the Explorer. In the rendered Explorer, check the default orbit and one changed pacing value against the exported INI.

To reproduce the reference measurements from the INET root with the simulation environment loaded, run the following in Bash.

```bash
cd tutorials/maritime
results=$(mktemp -d)
for close in 10.5 11 11.1 12 12.1; do
    inet --release -u Cmdenv -c Step4 -r 0 \
        "--*.buoy.app[1].contacts=\"0 10.0 $close\"" \
        --result-dir="$results/$close" || exit 1
done
grep -E 'buoy\.app\[1\] submitted |shore\.app\[1\] unique ' "$results"/*/*.sca
```

| Close time (s) | 10.5 | 11.0 | 11.1 | 12.0 | 12.1 |
|---|---:|---:|---:|---:|---:|
| Observed buoy submissions | 1 | 1 | 2 | 2 | 3 |
| Observed unique records ashore | 1 | 1 | 2 | 2 | 3 |

### C2 · P1 · Explain who retains and forwards a bundle

**Depends on** C1 for the revised bundle guide. Trace one Step4 record through [gateway admission and delivery](../../tutorials/maritime/doc/index.rst). Use the [developer trace](../../doc/src/developers-guide/ch-maritime-delivery.rst) to identify the agent and store as owners of retained data, the UDP adapter as scheduler and sender, and the sink as the freshness decision point. Check the bundle guide, tutorial diagrams, labs, learning map, Explorer, [network descriptions](../../tutorials/maritime/MaritimeTutorial.ned) and [configuration labels](../../tutorials/maritime/omnetpp.ini). Keep precise references to actual implementation names.

**Verify** that each event in the example has an observable outcome. With the default window, three admissions yield three unique deliveries. With an 8 s sink age limit, three admissions yield two unique deliveries and one expiry. Avoid implying that UDP submission confirms delivery or transfers responsibility to another node.

### C3 · P1 · Restore packet replay captions

**Depends on** nothing. In maritime showcase RST sources, move hidden video instructions into normal paragraphs immediately after the directive, following the [fleet demonstration](../../showcases/maritime/fleet.rst). Preserve the recordings and leave the site-wide video extension alone.

**Verify** by re-enumerating affected blocks. The first search found 44 instructions beginning with configuration names. Including prose openings brings the total to 48 captions on 44 pages. Match each caption to text near its video in the rendered article, check for duplicates and verify the referenced media loads. Inspect one surface and one underwater example in Firefox.

### C4 · P4 · Preserve experimental controls in tutorials and labs

**Depends on** C2 for Step4 terminology. Update the [tutorial](../../tutorials/maritime/doc/index.rst) and [labs](../../tutorials/maritime/doc/labs.rst). State the starting directory, enabled features and dependencies before the commands. Use one temporary results root with named subdirectories for variants sharing a configuration and repetition. Keep distinct configurations together where an existing analyzer expects them. Write laboratory plots outside tracked documentation assets.

Give learners a query, expected units, rounding tolerance and explanation for each graded measurement. For Step5, describe exactly which metrics the demonstration compares. Link to the [existing regression checks](../../tests/maritime/maritime.py) for broader coverage.

**Verify** by running the printed commands in order with empty output directories. Confirm that near, distant and cutoff Step1 runs remain independently readable, both Step3 energy measurements survive, and both Step4 age policies can be compared. Generate both Lab 2 charts from those instructions alone. Run MobileLocalized3d and MobileLocalizedVbf in Cmdenv for the required comparison. Only interactive viewing is optional. Run the tutorial and integration selectors.

### C5 · P2 · Guide model selection for navigation and cooperative missions

**Depends on** the existing research pages. Extend the [maritime overview](../../doc/src/users-guide/ch-maritime.rst) and [underwater chapter](../../doc/src/users-guide/ch-underwater.rst). Add two focused sections and link them from the overview. Reuse the [learning map](../../tutorials/maritime/doc/learning-map.rst) for the broader choice of models.

1. Contrast grouped ranging fixes from `RuntimeRangePositionEstimator` with individual range, motion and depth updates in `UnderwaterPositionFusion`. Follow one uncertain estimate through acquisition timing, anchor choice and waypoint acceptance.
2. Follow peer observations through task assignment, crossing avoidance, tracking, formation, leader recovery and charging. Identify which controllers use ideal local state, what arrives over the acoustic channel and what happens when reports expire.

**Verify** that a reader can select a model, identify its feature and find a runnable control for each section. Check the names and assumptions against the NED declarations and INI configurations. Use the existing research plots for numerical comparisons. Distinguish truth from estimates, synthetic errors from measured data, commanded motion from vehicle dynamics, and charging permission from mechanical capture. State which conclusions depend on scenario inputs.

### C6 · P3 · Trace a navigation decision and a cooperative failure

**Depends on** C5 for terminology. Extend the [developer ownership table](../../doc/src/developers-guide/ch-maritime.rst) and [underwater development chapter](../../doc/src/developers-guide/ch-maritime-underwater.rst). Link to the [testing chapter](../../doc/src/developers-guide/ch-testing.rst) for campaign mechanics.

- Trace sensor input, position update and waypoint decision in [ranging exchange](../../src/inet/applications/ranging/exchange/). Distinguish the controller’s arrival decision from anchor selection in `SyntheticRangingEndpoint::selectAnchor()`. Use the [anchor checker](../../showcases/underwaterranging/check_anchor_selection.py) to explain one policy change and its expected effect.
- Trace a lost docking confirmation in [cooperative applications](../../src/inet/applications/underwatercooperation/). Contrast `Docking`, `DockingLostConfirmation` and `DockingCrashCharging` in [formation-docking.ini](../../showcases/maritimecooperation/formation-docking.ini). Show who owns the lease, who starts charging and what a crash interrupts. Point readers to the fleet application files for assignment and re-election.

**Verify** each trace against actual handlers, signals and the relevant checker. Readers should be able to locate the decision and predict a control result. Avoid proposing a new extension API for an example.

## Second delivery — P5 and P6

### C7 · P5 · Teach an autonomous survey with existing configurations

**Depends on** C4 and C5. Add `tutorials/maritime/doc/autonomous-survey.rst` to the tutorial toctree and AUV learning track. Use four short exercises. Each starts from a known configuration, asks for a prediction and ends with a measured answer.

| Exercise | Input file | Configuration pair | Reader’s check |
|---|---|---|---|
| Position drift | [fusion.ini](../../showcases/underwaterranging/fusion.ini) | DeadReckoning / Fused | Compare 3D position error on matching seeds |
| Survey completion | [waypoint-navigation.ini](../../showcases/underwaterranging/waypoint-navigation.ini) | Naive / Guarded | Compare completion time and arrivals outside tolerance |
| Lost bids | [fleet-tasks.ini](../../showcases/maritimecooperation/fleet-tasks.ini) | FleetTaskNominal / FleetTaskRecovery | Count commitments at 3 s and 18 s |
| Energy budget | [energy-shared-dock.ini](../../showcases/maritimecooperation/energy-shared-dock.ini) | EnergyMissionUnaware / EnergyMission | Check return and battery energy separately |

Begin each exercise with its network, starting vehicle state and battery budget where modeled. Use matched repetitions 0–2 for navigation and run 0 for each cooperation case. No position estimate, roster or battery carries over between independent simulations. Link to the existing outage and shared-berth studies for extensions.

**Verify** the 16 learner runs in Cmdenv using direct queries on the paired results. Separately compare the conclusions with complete navigation and cooperation campaigns. The [fusion checker](../../showcases/underwaterranging/check_fusion.py) requires all 36 runs and campaign metadata. Do not feed partial exercises to full-study checkers.

### C8 · P6 · Make research results reproducible from the HTML pages

**Depends on** the existing four [navigation](../../showcases/underwaterranging/doc/) and seven [cooperation](../../showcases/maritimecooperation/doc/) pages. Audit each page for missing INI references, controls, runs, metric definitions, checker and reproduction instructions. Fill gaps and link to experiment notes for detailed matrices. Distinguish the single-example command from the full study. Ensure experiment notes remain usable when their repository-relative links are unavailable in a standalone download.

Start with fusion error during an outage and docking energy over time. Inspect the existing diagnostic figures before adding plots. Promote a readable panel when it explains a result that a summary bar hides. Identify single runs and three-seed means explicitly.

**Verify** all eleven pages against checker output. Confirm that each plot can be traced to its data and that the reader can reach the source and analysis instructions from the built site.

## P7 and P8 — optional follow-ups

These are evaluation questions, outside the planned commit series. Use the landing page, Explorer and labs as they stand after C1–C4 unless the checks expose a specific gap.

| Priority | First check | Expand only if needed |
|---|---|---|
| P7 · Interactive tools | Try the existing optical controls against Step3 at 0.32 and 0.34 per metre. Compare the exported snippet with the actual configuration. | Add a preset if reproducing the example requires undocumented settings. Consider geometry or energy calculators only with a defined simulation reference and boundary cases. |
| P8 · Discovery and checks | Find a first run, a no-GUI fleet example and an experiment with a measured control using the existing landing page and learning map. | Repair missing links or labels first. Add filtering only for demonstrated discovery problems. Automate repeated caption or link checks in existing tooling before considering a new job. |

## Verification and release criteria

Return to the repository root after the Step4 example. Use the [documentation build instructions](../../doc/src/README.md) and [simulation prerequisites](../../tests/maritime/README.md). Use each entry’s verification above as the minimum for that change. Run tutorial and integration for C4 and check navigation and cooperation evidence for C7–C8. Reuse prior campaign results only when configuration, simulation code and build inputs match. Reserve the complete documentation build for cross-section validation. The commands below are independent.

```sh
doc/src/build --no-fonts
python3 tests/maritime/maritime.py tutorial integration --mode release
python3 tests/maritime/maritime.py navigation cooperation --mode release --jobs 4
```

Compare warnings with the parent build. Check changed pages for broken local targets and anchors, missing captions, media playback and readable diagrams at normal HTML width. Preserve maritime icons, consistent typography and colors, transparent plot backgrounds and existing Qtenv captures. Record the tested commands, outcomes and remaining limitations with the change. Check three reader journeys in the rendered site.

- A new user reaches an acoustic run from the overview and confirms delivery.
- A researcher reproduces a navigation comparison and identifies its limits.
- A developer locates the docking decision and the regression that checks it.
