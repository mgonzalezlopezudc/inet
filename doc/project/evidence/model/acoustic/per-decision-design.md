# Acoustic PER decision lifetime investigation

> **Kind:** decision · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U2 acoustic PHY plan](../../../../../plan/pending/u2-acoustic-phy.md)

The investigation established the need for a radio-owned decision boundary.
A time-only medium guard admits a premature query at the exact reception-end
timestamp. A second scratch probe paired a dedicated radio and medium and
rejected earlier same-time and aborted reception queries. It led to the
approved implementation that commits privately during the eligible end
callback and serves cached outcomes to public queries. The results below
describe the design probes. The [generic receiver](per-receiver.md) and
[JANUS binding](../../../../../tests/protocol/janus/per-reception.md) record
production acceptance.

## Production path and ownership

`Radio::startReception` calls `IRadioMedium::isReceptionAttempted`.
`RadioMedium` creates a temporary interference object and calls the receiver's
`computeIsReceptionAttempted`; this path does not call
`computeReceptionDecision` or evaluate success. It can serve as an attempt
preview, subject to the receiver keeping its eligibility/attempt methods
side-effect free; it is not a prediction of final success.

On the normal whole-signal path `Radio::endReception` checks that the timer
remains in `attemptedReceptionTimers`, that the radio is in receiver mode and
that the arrival end equals the current simulation time. It then calls
`getReceptionDecision`, followed by `receivePacket` and result construction.
`ReceiverBase::computeReceptionDecision` short-circuits possible, attempted,
and successful in that order. A table receiver can override its own success
and result methods, but it cannot infer the radio's active timer membership
from an arbitrary public medium query. `continueReception` also queries
success for separated parts, so the proposed profile must enforce
`separateReceptionParts=false` at setup.

`RadioMedium::isReceptionSuccessful` calls `getReceptionDecision`, as does
`computeReceptionResult`; both are therefore committing entry points. The
virtual `getReceptionDecision` caches by receiver, transmission and signal
part in `CommunicationCacheBase`. New overlapping arrivals clear cached
interference, noise and SNIR but deliberately retain cached decisions. The
per-transmission cache entry owns those decisions until removal. A search of
the checkout's C++ call sites found the normal radio and medium paths above;
this does not rule out plugins, signal listeners or future direct receiver
calls. An observer that invokes the committing interface is enough to expose
the problem. `abortReception` removes the timer from attempted receptions;
the normal radio end path then ignores it, but a separate external query is
not constrained by that timer check.

## Executed local probes

The earlier threshold-only production-path probe is
`/tmp/inet-per-lifetime.Lv1lIs/probe/PerDecisionProbe/test.out`, generated from
`/tmp/inet-per-lifetime.Lv1lIs/PerDecisionProbe.test`. With a wanted frame
arriving at 1.1–1.44 s and an overlapping interferer added at 1.25 s, the
ordinary control finished with minimum SNIR 0.998068 and a bit-error frame.
An early success query before the interferer cached success, so the other run
reported that same final minimum SNIR but delivered the frame without the
bit-error flag. This reproduces the stale decision; it is a deterministic
threshold example, not a random PER experiment.

The scratch source and logs are in `/tmp/inet-per-guard-probe/`. A derived
`AcousticRadioMedium` binds a scratch `RadioMedium` subclass, whose virtual
`getReceptionDecision` rejects non-whole parts and calls before reception end;
its `computeReceptionDecision` counts cache misses. Two debug runs both used
the same late interferer and did a noncommitting `isReceptionAttempted` query
at 1.25 s. One also attempted and caught a rejected early outcome query. Both
ended with SNIR 0.998068, bit error 1, two matching repeated final success
queries, and exactly one decision computation. In the second run an observer
event pre-scheduled at 1.44 s successfully committed before the radio's end
event. This last result is the reason a time-only guard is insufficient even
though the final deterministic result happened to match.

```sh
source /home/miguel/omnetpp/setenv -q
cd /tmp/inet-per-guard-probe
opp_makemake -f -o guardprobe -I/opt/workspace-opt/inet-maritime/src \
  -L/opt/workspace-opt/inet-maritime/src -lINET_dbg
make MODE=debug -j2
LD_LIBRARY_PATH=/opt/workspace-opt/inet-maritime/src ./guardprobe_dbg \
  -u Cmdenv -r 0..1 -n /opt/workspace-opt/inet-maritime/src:. \
  --check-signals=true omnetpp.ini _defaults.ini > run-tie.log 2>&1
```

`run-tie.log` records both controls, the caught query and exact-end tie. This
probe counts decision computations, not RNG draws. It has not tested a
probabilistic receiver, endpoint probabilities, visualizer attachment, or
an aborted reception with an observer query. The original fixture contains a
half-duplex stimulus, but this scratch comparison did not execute it.

## Scoped end-callback probe

`/tmp/inet-per-scoped-probe/` contains a second, scratch-only implementation.
`ScopedRadio::endReception` checks the same attempted-timer membership,
receiver mode and arrival-end conditions as `Radio::endReception`, requires
the whole part and temporarily authorizes its exact receiver/transmission
pair around the base end callback. The medium's virtual decision method
admits the first decision only for that pair while authorized; a public
query is allowed afterward only when the communication cache already holds
the decision. The guard clears the temporary authorization on normal return
and exceptions. This duplicates the base eligibility predicate and is evidence
of a possible seam, not a production-ready API.

The debug probe ran three cases (`run-scoped.log`):

| Case | Observation |
| --- | --- |
| Late interferer, preview, no early outcome query | Final minimum SNIR 0.998068, bit-error frame, one decision computation; repeated final queries agree. |
| Same late interferer, early query and earlier-priority exact-end observer | Both premature queries rejected; final SNIR and bit-error frame match the control, with one computation and matching repeated final queries. |
| Half-duplex abort before end, earlier-priority exact-end observer | Observer and subsequent arrival-ended query rejected; zero decision computations and no received frame. |

The probe's observer event was scheduled during initialization for 1.44 s,
before the reception end timer was created. Its rejection therefore covers the
specific same-time ordering that defeated the time guard. The aborted case
changes the radio to transmitter mode at 1.2 s, after reception starts, and
ends the simulation after the original arrival ends. It does not exercise a
probabilistic table, independently count RNG draws, test other same-time
orders or attach a visualizer. The counter measures computations; zero
computations in this threshold-only fixture is not a measured PER draw count.

```sh
source /home/miguel/omnetpp/setenv -q
cd /tmp/inet-per-scoped-probe
make MODE=debug -j2
LD_LIBRARY_PATH=/opt/workspace-opt/inet-maritime/src ./guardprobe_dbg \
  -u Cmdenv -r 0..2 -n /opt/workspace-opt/inet-maritime/src:. \
  --check-signals=true omnetpp.ini _defaults.ini > run-scoped.log 2>&1
```

## Synthetic probability and result witness

`/tmp/inet-per-synthetic-probe/` extends the paired guard with a scratch
`GenericReceiver` subclass and a decision object carrying one synthetic PER.
It counts the actual calls to `doubleRand()` and the synthetic prediction
lookup, and publishes the committed decision's PER through `ErrorRateInd` at
result construction without another lookup or draw. The result witness clears
bit and symbol error predictions to NaN; the synthetic packet probability
does not imply either quantity. The seven runs in `run-synthetic.log` passed:

| Synthetic PER | Control and observer result | Lookups / draws per eligible attempt |
| --- | --- | ---: |
| 0 | Both receive the frame | 1 / 0 |
| 1 | Both receive a bit-error frame | 1 / 0 |
| 0.5 | Both use the same seed-42 draw, 0.37454, and receive a bit-error frame | 1 / 1 |
| 0.5, aborted | No completed frame; early and exact-end observers rejected | 0 / 0 |

The paired observer runs issue both an early query and the earlier-priority
exact-end query; repeated post-commit reads agree. All six eligible runs
asserted that the delivered packet's PER tag equals the committed prediction.
This verifies the scratch witness on its finite-SNIR path, not a table parser,
zero/infinite-SNIR eligibility, statistical calibration, the radio's recorded
histogram or a visualizer-on/off run. The witness modifies the packet owned by
the freshly created result through a local const cast after calling the base
result method; a production implementation needs an explicitly reviewed
ownership-safe result construction path.

```sh
source /home/miguel/omnetpp/setenv -q
cd /tmp/inet-per-synthetic-probe
make MODE=debug -j2
LD_LIBRARY_PATH=/opt/workspace-opt/inet-maritime/src ./guardprobe_dbg \
  -u Cmdenv -r 0..6 -n /opt/workspace-opt/inet-maritime/src:. \
  --check-signals=true omnetpp.ini _defaults.ini > run-synthetic.log 2>&1
```

## Identity and sender enforcement

`GenericTransmission` has a transmitter identity, packet and represented
timing/analog properties, but no modem-profile identifier. Equal length,
band and duration do not establish profile equality. A local scratch
`GenericRadio::encapsulate` override rejected a 41-bit payload before
`RadioMedium::transmitPacket` and stamped a custom packet tag for a valid
40-bit payload; the `signalAdded` listener read profile 7 from
`ITransmission::getPacket()`. `run-stamp.log` contains both successful runs;
`run-invalid.log` records the expected unsupported-length error before a
signal-added observation. This demonstrates a local simulation binding, not
an immutable on-air identifier, a serialization contract or protection
against all packet mutation. The tag is not retained automatically on the
received packet: `ReceiverBase::computeReceivedPacket` duplicates the
transmission packet and clears its tags.

`JanusTransmitter::createTransmission` already validates its own protocol tag
and 64-bit length before constructing a `GenericTransmission`, and
`JanusRadio` supplies dimensional band settings to its replaceable receiver.
It does not stamp the scratch profile identity. A generic radio subclass
therefore does not by itself solve the JANUS binding; a profile-aware JANUS
sender or an explicitly approved paired-configuration contract is needed.
The latter can reject mismatched declared peers at setup and check represented
properties at reception, but cannot distinguish two actually transmitted
profiles with identical represented properties. Generic strict identity
requires a specified transmitter-owned immutable transmission identity and
corresponding sender enforcement, including a JANUS binding; alternatively
the strict variant stays gated.

A separate local witness in `/tmp/inet-per-profile-probe/` derives a
`ProfiledTransmission` from `GenericTransmission` with a constructor-set
`const` profile ID, and a `GenericTransmitter` subclass constructs it after
checking the payload length. The receiver checks the dynamic transmission
type and identity in `computeIsReceptionPossible`, before lookup or draw.
The eight runs in `run-profile.log` passed: the preceding seven probability
cases with profile 7, and profile 8 against an expected profile 7 with the
same size, band and duration. The latter was not attempted and had zero
lookups and draws. `run-invalid-transmitter.log` records a 41-bit payload
rejected inside transmitter creation before `signalAdded`. The source radio's
earlier tag check was removed for that rejection experiment. This identity is
immutable within the created C++ transmission object and available for its
cache lifetime; it is not an on-air field or a guarantee against malicious
simulation modules. The prototype copies generic transmitter construction
logic, so a production version must avoid or explicitly maintain that
duplication and define profile identity, lifecycle and feature compatibility.

The JANUS transmitter independently constructs `GenericTransmission` after
checking its baseline protocol and length. It cannot emit the subtype through
configuration alone. An opt-in JANUS transmitter must construct the same
profile-bearing subtype (or a shared profile-bearing transmission interface)
and preserve its existing validation and timing, while an opt-in JANUS radio
must supply the scoped end boundary. This is a source-level binding proposal;
it was not executed or claimed to model a JANUS waveform.

```sh
source /home/miguel/omnetpp/setenv -q
cd /tmp/inet-per-profile-probe
make MODE=debug -j2
LD_LIBRARY_PATH=/opt/workspace-opt/inet-maritime/src ./guardprobe_dbg \
  -u Cmdenv -r 0..7 -n /opt/workspace-opt/inet-maritime/src:. \
  --check-signals=true omnetpp.ini _defaults.ini > run-profile.log 2>&1
# A separate run with --*.probe.invalidLength=true is expected to fail.
```

## Proposed commit and metadata contract

The scoped probe supports a candidate opt-in radio/medium contract in which
only the radio's eligible whole-signal end path authorizes a first decision for
the specific receiver/transmission; other calls either use a noncommitting
preview or reject until a committed decision exists. Production design must
avoid the scratch predicate duplication or prove that it remains equivalent,
and specify reentrancy, nested callbacks, same-time event order, cancellation,
radio-mode changes, cache removal and multiple receivers. A test of
`simTime()` alone is inadequate. The guard in this experiment applies to the
whole medium: mixed unpaired radios and premature generic observers may fail.
Feature-gate the paired components, validate compatible radio/medium bindings
at setup, and preserve the original medium and radio defaults. A generic-radio
subclass does not cover `JanusRadio`, which extends `Radio` directly; JANUS
requires its own compatible opt-in radio binding or an approved shared seam.
This proposal and its caller, lifecycle and compatibility surface require
approval before production implementation.

For a concrete approval decision, the proposed strict variant comprises: an
optional feature with paired generic radio, medium and transmitter; a
receiver that accepts only the configured immutable profile identity and
represented band, duration and length; a scoped first-decision authorization
at the eligible whole-signal radio end; and a cached decision that retains the
table prediction for ownership-safe result metadata. A separate opt-in JANUS
radio and transmitter binding would preserve JANUS baseline checks and timing.
Setup must reject an unpaired medium/radio, unsupported split receptions and
invalid profile configuration. The design must specify direct calls to the
receiver's public decision API and prevent them from bypassing the boundary,
plus cache teardown and callback reentrancy. This needs a reviewed contract
before it is implemented; the existing C3 receiver-only scope is insufficient.

The receiver's committed decision should retain the selected table prediction
alongside the single outcome, so result construction publishes that exact
prediction without a second lookup or draw. `ReceiverBase::computeReceptionResult`
adds `ErrorRateInd` values 1 at zero maximum SNIR and 0 at infinite minimum
SNIR; a derived PER receiver must replace or suppress these inherited endpoint
values on its own result path without inventing bit or symbol error rates.
`Radio.ned` records `packetErrorRate(packetSentToUpper)`, whose result filter
reads `ErrorRateInd.packetErrorRate`; test both the tag and this statistic.
Preserve legacy receiver behavior. Until this path is exercised, nontrivial
endpoint table reporting remains gated.

The planned fixtures are `tests/unit/AcousticPerTable_1.test`,
`tests/module/AcousticPerReceiver_1.test` and
`tests/protocol/janus/JanusPerReception.test`, with synthetic binomial trials
under `tests/validation/acoustic/`. The installed validation entry is
`opp_run_validation_tests --load . -p inet`; `inet.opp` routes it to
`inet.test.validation:run_validation_tests`, which uses explicit task and
check-function registration in `python/inet/test/validation.py`. Merely adding
an INI under `tests/validation` does not register a binomial check. The
separate `opp_run_statistical_tests` compares stored scalar baselines and its
current project configuration pins run 0; it is not by itself the planned
10,000 independent-trial exact binomial test.

Before C3 approval, select the commit-boundary and sender-identity contracts,
then execute matched-seed normal, late-interference, pre/post query,
same-time, aborted, and visualizer-on/off probes with explicit lookup and RNG
counters for p=0, p=1 and 0<p<1. Verify dimensional JANUS binding, cleanup,
table endpoints and the result statistic; specify independent streams and
the planned binomial acceptance intervals. No empirical PER calibration or
JANUS waveform conformance follows from these synthetic checks.
