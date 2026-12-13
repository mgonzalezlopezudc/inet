# Native acoustic pilot observation

[AcousticPilotObservation_1.test](AcousticPilotObservation_1.test) runs
the four-pilot synthetic observable with native radio events. Each
source sends a generic frame whose bitrate, header and payload make it
last 5 ms. The production acoustic medium propagates it over 15 m in
10 ms. At the listening radio, the fixture checks exactly one
whole-frame start and end for each source and verifies both timestamps.
The receive threshold prevents packet decoding from contributing
observations.

```mermaid
flowchart LR
    S["Generic radios with configured carriers"] --> M["AcousticRadioMedium"]
    M --> L["Listening radio"]
    L -->|"Whole-frame arrival events"| X["Test-local complex mixer"]
    L -->|"Transmit state"| X
    X -->|"Timestamped complex or unavailable sample"| R["Experimental sample receiver"]
    R -->|"Normalized round or incomplete"| D["Fixed pilot bank"]
    D --> O["Detected frequencies or incomplete"]
```

The mixer reads the carrier from each transmission's analog model.
It adds a rectangular complex sinusoid with a fixture-assigned gain
while that path is active. The native radio events run before the
sampling event at a shared timestamp, so a path contributes from its
start tick through the tick before its end. The listener's own
transmission marks the corresponding samples unavailable. The mixer
supplies synthetic gains, constant phases and bounded noise. The
experimental sample receiver checks the configured round epoch and
125 µs cadence against each message timestamp and delivery tick.
It divides finite complex values by a positive finite gain reference
and checks the normalized values before applying the fixed pilot bank.
At the configured round end it produces an incomplete result for a
missing message, an unavailable or nonfinite sample, normalization or
correlation overflow, or an invalid timestamp, epoch, cadence or gain reference.
The fixture checks result delivery at 1.105 s, or at 1.10584 s and
1.106 s for the intentionally incorrect cadence and epoch controls.
The detector receives no
source identities, arrival events or path gains.

| Controls | Expected result |
| --- | --- |
| Silence and arrivals at 10 and 100 ms | Silence yields an empty set. Both delay endpoints yield detections. |
| Two coincident, adjacent and overlapping bursts | Every assigned distinct frequency is detected. |
| Four coincident pilots and a bounded near–far case | All active frequencies are detected despite the gains and phases. |
| One amplitude-5 pilot and one amplitude-0.20 pilot | The strong pilot also reports an absent neighbor. The weak pilot goes undetected. |
| Adjacent reuse, equal-phase coincidence and opposing-phase coincidence | The first two cases produce one detected frequency. The exact sample check confirms continuity or equivalence to a single full-amplitude burst. Equal and opposite bursts cancel in every sample. |
| Own transmission coinciding with the earliest arrival | Forty required samples are unavailable and the result is incomplete. |

A frequency detection corresponds to one contender only if each peer
has its own pilot and sends at most one burst per round. The fixture
qualifies event timing and the synthetic observable within the stated
bounds. The receiver sample period stays fixed at 125 µs.
[T-Lohi pilot design and bounds](../../doc/project/evidence/model/acoustic/t-lohi-design.md#distinct-frequency-pilot-experiment)

## Sampling phase, carrier offset and echo

Twenty additional controls use one 0.5-amplitude pilot without added
noise. Fractional transmit times change the native arrival phase. The
frequency sweep changes the native transmitter carrier while the
detector uses the same fixed bank. The fixture starts and stops a
test-local replica a configured delay after the actual radio arrival
events. The replica has the direct path's carrier and a selected complex
gain relative to it. This prescribed two-path channel exercises sample
availability, phase and cancellation without estimating physical
multipath from geometry.

| Stimulus | Observed score and outcome |
|---|---|
| In-window arrivals at quarter, half and three-quarter sample phases | Assigned score 0.5 in all three controls. |
| Arrival 31.25 µs past the last configured opening | The last correlation window contains 39 of 40 pulse samples. Assigned score 0.4875. |
| Carrier errors of ±100, ±125 and ±150 Hz | Assigned scores 0.318392, 0.254750 and 0.212288. The ±150 Hz cases miss. At ±125 Hz the score is only 0.004750 above the threshold, smaller than the original 0.02 noise bound. |
| Carrier errors of +600, +700 and +800 Hz | No detection at +600 Hz. Only the neighboring pilot is detected at +700 and +800 Hz, with scores 0.318392 and 0.5. |
| Equal-amplitude opposite-phase replica delayed by 0.25, 10, 19, 21 or 40 samples | Assigned scores 0.0125, 0.125, 0.2375, 0.2625 and 0.5. The first three miss. The sampled threshold crossing is bracketed by 2.375 and 2.625 ms delay for this gain and phase. |
| Equal-amplitude in-phase replica delayed by a quarter sample | Assigned score 0.9875. |
| A three-quarter-sample offset, +100 Hz carrier error and a 10-sample opposite-phase replica | Assigned score 0.121843. No pilot is detected. |

These are discrete synthetic controls at the declared amplitudes and
phases. The fixture selects an experimental receiver module that takes
an ordered receiver-local sample stream, with explicit availability,
epoch, cadence and gain reference. The doubled raw-gain control returns
the same score after normalization. Nine controls check incomplete
results for incorrect sample time, zero gain, an unavailable sample,
incorrect cadence, incorrect epoch, a nonfinite value, a dropped
message and normalization and correlation overflow. Half-duplex
masking exercises the same missing-sample path using the native radio
transmit state. Frequency assignment and the handling of incomplete
rounds belong to the access profile. Physical IQ acquisition,
empirical multipath, clock drift, spectral occupancy, near–far behavior
and energy still need measurements.

Run the module test from the INET root after activating the OMNeT++
and INET environments. These commands use the existing INET libraries
and compile the fixture in temporary directories.

```sh
pilot_repo="$PWD"
pilot_test="$pilot_repo/tests/module/AcousticPilotObservation_1.test"
pilot_work="$(mktemp -d)"
for pilot_mode in debug release; do
  mkdir "$pilot_work/$pilot_mode"
  (
    cd "$pilot_work/$pilot_mode" || exit
    pilot_suffix=
    if [ "$pilot_mode" = debug ]; then pilot_suffix=_dbg; fi
    opp_test gen -w "$PWD" "$pilot_test" &&
      opp_makemake -f --deep -o PilotControl -I"$pilot_repo/src" \
        -L"$pilot_repo/src" "-lINET$pilot_suffix" &&
      make -j2 MODE="$pilot_mode" &&
      opp_test run -w "$PWD" -p "$PWD/PilotControl$pilot_suffix" \
        -a -n "'.;$pilot_repo/src'" -- "$pilot_test"
  ) || exit
done
```

Each mode runs 43 cases at seed sets 0 and 1. The seven original
bounded cases assert an absent score at most 0.224337 and a present
score at least 0.275663. The next six cases check expected failure,
ambiguity or incomplete results. Each additional sweep case checks
the exact half-open waveform support, assigned score within 0.000001,
and detected set. Ten interface cases check gain normalization
and incomplete results. Debug and release each passed all 86 runs with
identical reported scores. The highest absent score in the original
bounded controls was 0.102501 and the lowest present score was
0.499312 at the reported precision. In an isolated test mutation,
sampling before the radio events made the first post-guard sample
unavailable and triggered the native availability assertion. A second
mutation sampled before the delayed path activated at the same tick
and triggered the exact waveform assertion at sample 650.
