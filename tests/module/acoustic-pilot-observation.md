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
    X -->|"Complex or unavailable sample every 125 µs"| D["Fixed pilot bank"]
    D --> R["Detected frequencies or incomplete"]
```

The mixer reads the carrier from each transmission's analog model.
It adds a rectangular complex sinusoid with a fixture-assigned gain
while that path is active. The native radio events run before the
sampling event at a shared timestamp, so a path contributes from its
start tick through the tick before its end. The listener's own
transmission marks the corresponding samples unavailable. The mixer
supplies synthetic gains, constant phases and bounded noise. The
detector reads the sample sequence and its fixed frequencies and
observation window. It receives no source identities, event
timestamps or gains.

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
bounds. A physical IQ source, multipath, fractional arrival times,
frequency and clock error, spectral occupancy, empirical near–far
performance and energy calibration require separate evidence.
[T-Lohi pilot design and bounds](../../doc/project/evidence/model/acoustic/t-lohi-design.md#distinct-frequency-pilot-experiment)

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
        "$pilot_test" -a -n ".:$pilot_repo/src"
  ) || exit
done
```

Each mode runs 13 cases at seed sets 0 and 1. The seven bounded cases
assert an absent score at most 0.224337 and a present score at least
0.275663. The other six cases check the expected failure, ambiguity
or incomplete result. Debug and release each passed all 26 runs with
identical reported scores. The highest absent score in the bounded
controls was 0.102501 and the lowest present score was 0.499312 at
the reported precision. In an isolated test mutation, sampling before
the radio events made the first post-guard sample unavailable and
triggered the native availability assertion.
