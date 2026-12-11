# Synthetic acoustic PER receiver evidence

> **Kind:** evidence · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U2 acoustic PHY plan](../../../../../plan/pending/u2-acoustic-phy.md)

The optional `AcousticPerRadio` pairs a generic transmitter and receiver with
`AcousticPerMedium`. The transmitter stamps its configured profile identity
into a transmission-owned immutable value and rejects an unsupported packet
length or bitrate before adding a signal to the medium. The receiver checks
identity, payload and frame sizes, represented band, and separately quantized
header/data duration before an attempt. The profile fixes the preamble to
zero. The medium permits the first outcome only from the radio's eligible
whole-signal end callback; public early decision/result requests and direct
receiver outcome computations are rejected. Later medium queries read the
cached decision. This dedicated medium accepts only paired PER radios.

The metadata file is versioned `key=value` text and the table is a CSV with
header `snir_db,per`. Required metadata identifies the profile, band, frame
and payload lengths, bitrate, modulation, encoding, conditional-on-attempt
conditioning, whole-frame window, stationary-AWGN channel, statistic (`min`
or `mean`), dB units, sensitivity convention, provenance, licence, tool
version, nonnegative integer seed, positive integer trials and uncertainty. Rows must have strictly increasing
finite SNIR values and probabilities in [0,1]. Interpolation is linear in dB;
values outside the table range use the nearest endpoint and are counted. The
user must select the matching table and metadata together; binding an external
calibration artifact to a digest and provenance is a separate calibration
gate. A prediction from
time-varying interference is an approximation outside the stated stationary
AWGN domain, and the synthetic curves here carry no calibration claim.

An eligible decision stores its SNIR and predicted PER once, drawing only for
an interior probability. The resulting packet retains the committed PER in
`ErrorRateInd`; bit and symbol error probabilities are NaN because the table
does not provide them. The receiver records `PER attempts`, `PER failures`
and `PER outside table range` separately. The radio's existing
`packetErrorRate` statistic reads the same packet indication.

## Executed checks

The local debug plugin built the production sources against the current INET
debug library. Native `opp_test` ran `AcousticPerTable_1.test`,
`AcousticPerReceiver_1.test` and `AcousticPerInvalidLength_1.test` with signal
checks enabled: three test files passed. The receiver file contains nine
scenarios: exact probabilities 0 and 1, one seeded interior draw, half-duplex
abort, wrong profile with identical represented size/band/duration,
ineligible sensitivity, zero received power, and zero and infinite SNIR. It checks early and
earlier-priority same-time queries, repeated committed reads, direct receiver
query rejection, packet indication and the receiver-specific RNG draw count.
The two numerical SNIR endpoint cases use extreme synthetic noise and energy
threshold values to reach the numeric paths; they are not physical scenarios.
Both recorded a PER histogram mean of 0.5 and one out-of-range lookup, rather
than the base receiver's hardcoded endpoint PER. The invalid-length file
expects the error and checks that no transmission starts. Separate negative
debug invocations rejected split reception and missing metadata without a
teardown crash. Artifacts are in `/tmp/inet-acoustic-per-production/`.
The unit fixture also rejects negative, fractional or overflowing seeds and
zero, negative or nonnumeric trial counts. A positive transmitted waveform
passed through a test-only zero path-loss factor produced a measured 0 W at
the receiver; the arrival was observed but no outcome, draw or packet resulted.
Directly configuring zero transmit power does not reach receiver eligibility:
the existing dimensional transmitter's boxcar function requires positive
power when constructing a signal.

The synthetic distribution campaign ran once at seed set 42 with a dedicated
receiver RNG. Each of `SyntheticPer01`, `SyntheticPer05`, and
`SyntheticPer09` under `tests/validation/acoustic/` attempted 10,000 frames.
The exact two-sided binomial acceptance interval uses family alpha 0.01 with
Bonferroni adjustment for three probabilities.

| PER | Failures / attempts | Acceptance interval |
| ---: | ---: | ---: |
| 0.1 | 1022 / 10000 | 913–1089 |
| 0.5 | 5011 / 10000 | 4853–5147 |
| 0.9 | 8994 / 10000 | 8911–9087 |

All three counts lie inside their predetermined intervals. These runs test
synthetic sampling, not field performance or a modem error model.

A separate incremental debug build used the frozen pre-C4 C3 sources and the
existing isolated U4 build tree. `AcousticPer`, `AcousticPerValidation` and
the required Acoustic, GenericRadio, Mobility and Queueing features were on;
JANUS, VDES and AcousticChannelImport and their example/test features were
off. The older U4 gateway and networking features remained enabled. The
disabled channel-import NED folders were present and excluded. All three
focused test files passed again with signal checks. The isolated library
SHA-256 was `b438def1ae19b023a024409955f9d5fed5e7ce573b8679651957e8c1f704864a`;
feature list, build and test logs are under `/tmp/inet-c3-frozen/`.

The integrated debug library reproduced the three sampling counts through
`opp_run_validation_tests --load . -p inet -m debug --no-build -w '^tests/validation/acoustic$'`.
The validation runner applies its working-directory selection before
constructing unrelated tasks whose simulation may be disabled. All three
existing maritime propagation validation cases passed their separate release selection.

An animated Qtenv reproduction enabled the stock `MediumCanvasVisualizer`
with fixed endpoints, PER 0.5, seed set 42 and a 6 s limit. The matched Cmdenv
control disabled signal visualization. Both accepted ten attempts, recorded
three failed receptions and returned the same ten 0.5 PER values at 1.44 s
through 5.94 s in 0.5 s steps. The configuration, logs and scalar/vector
files are in `/tmp/inet-per-canvas.wStVX7/`. The radio commits before public
observation signals. The precommit path uses a dedicated synchronous medium
with a cache-only public outcome query.

The JANUS binding has its own acceptance evidence. An empirical receiver
claim requires an independent matched profile and calibration data.
