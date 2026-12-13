# Mobile acoustic replay qualification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U11](../../../../../plan/pending/u11-dynamic-acoustic-channels.md)

The version 2 offline validator shares the version 1 channel CSV checks. Its manifest binds each endpoint to a hashed BonnMotion trace, requires 1 ns ticks and bounds snapshot age, packet duration and input size. The version 1 entry point continues to accept only schema version 1.

Generate and validate the synthetic fixture from the repository root.

```sh
fixture_parent="$(mktemp -d)"
python3 examples/acousticchannels/scripts/generate_mobile_channel_fixture.py "$fixture_parent/dataset"
python3 examples/acousticchannels/scripts/validate_mobile_channel_dataset.py "$fixture_parent/dataset"
python3 -m unittest discover -s examples/acousticchannels/scripts
```

In the generated fixture both endpoints move east at 1 m/s and their separation at departure stays 150 m. With sound speed 1500 m/s the frozen-geometry delay is 0.1 s. Gain is a synthetic input. The tests also check sample selection around a knot, the last allowable hold age, hashes, row and byte caps, both directed links and deterministic output.

At 1 ns resolution the last departure in `[0,12)` is 11.999999999 s. With maximum packet duration 0.02 s and delay 0.12 s, the latest arrival end is 12.139999999 s. If the medium reserves another 0.03 s for cache retention, the latest retention bound is 12.169999999 s. The offline validator checks that arrival arithmetic fits the signed tick range. The runtime binding must separately qualify the dimensional time limit and the effective medium retention bound.

The medium calls propagation while registering a transmission and retains the resulting arrival. Both imported propagation and imported path loss call the same dataset lookup with the original transmission start time. V2 checks both endpoint positions during propagation against the validated tracks at that tick. Later attenuation uses the same immutable dataset value and the bound identities. The stationary v1 binding still verifies its configured positions. [Radio medium](../../../../../src/inet/physicallayer/wireless/common/medium/RadioMedium.cc#L519) · [Imported lookup](../../../../../src/inet/physicallayer/wireless/acousticimport/AcousticChannelData.cc#L669)

## Runtime v2 reader and playback binding

The v2 reader uses the existing JSON and directed CSV grammar with explicit v2 fields, exact 1 ns times and bounds on serialized input, endpoint count, link count and frequency rows. It hashes each bounded buffer before parsing it. The SHA-256 implementation is scoped to the acoustic importer and checked against independent empty, short, padding-boundary and binary-message digests. The hash checks match files to their manifest. [NIST SHA-256 test vectors](https://csrc.nist.gov/Projects/Cryptographic-Algorithm-Validation-Program/Secure-Hashing)

Ordinary BonnMotion reads its filename cache during local initialization, before the first mobility update. The opt-in mobile subclass asks the channel-data owner for its validated line during local initialization. The owner loads once on first use, so either declaration order is safe. The subclass checks the configured canonical file, endpoint ID, 3D mode and line number, then uses the original segment playback with the in-memory line. At the final initialization stage the importer verifies each actual antenna mobility and the full radio set. [BonnMotion local initialization](../../../../../src/inet/mobility/single/BonnMotionMobility.cc#L42) · [Mobile subclass](../../../../../src/inet/physicallayer/wireless/acousticimport/MobileAcousticMobility.cc)

Four native debug tests passed in an isolated link using the current acoustic import sources and the checkout's existing debug objects. These were `AcousticChannelData_1`, `AcousticChannelJsonQualification_1`, `AcousticMobileDataset_1` and `AcousticMobileBinding_1`. The two binding declaration orders produced the same intermediate positions. Manual configurations rejected swapped filenames with identical starting positions and a nonzero line number. Independently rehashing a trace with a trailing word reached the parser and failed during local initialization in both declaration orders. Logs and the linked test library are under `/tmp/inet-u11-reader.qJIx3Omd`. The scoped architecture check passed.

## Runtime v2 replay

C2 opts in on `ImportedAcousticRadioMedium.mobileReplay`. The duration limit from the dataset controls the latest arrival bound. The medium's configured maximum transmission duration must be at least that large and separately controls retention. The time-bound test checks exact arrival and retention ticks, inclusive representable retention and refusal one tick beyond it. The production fixture checks the actual cached deadline and confirms the cache is empty after the final expected purge.

The real-radio fixture sends 10 ms frames at 9.98 and 10 s. The second arrives first on [10.08,10.09) s with 80 pW received power. The first arrives on [10.10,10.11) s with 40 pW. The receiver has moved 0.08 and 0.12 m from the respective departure positions before those gains are queried. The fixture uses zero position tolerance and checks the saved and live positions separately. Separate transmissions at 4.999999999 and 5 s use the old and new samples respectively. An asymmetric reverse path, zero-gain path, exact 20 ms packet and final valid departure also pass.

Mobile playback evaluates position from the absolute segment time between knots. It retains BonnMotion's knot transitions and final hold. Repeated 100 ms position queries before an exact 1 s check reached the same coordinates as the declared track. The zero-tolerance radio fixture and binding fixture both passed after this correction.

`ImportedAcousticMobile_1.test` passes with seven valid scenarios including the zero-gain control, and five expected refusals. The refusals cover a one-tick airtime overrun, a cache below the declared frame limit, a departure at the exclusive end, a displaced receiver at departure and an incompatible band. Alongside it, eight focused dataset, binding, time, spectrum, overlap and horizon regression test files passed. The isolated native debug run and logs are under `/tmp/inet-u11-mobile.abqa9C5e`. See the [radio fixture](../../../../../tests/module/ImportedAcousticMobile_1.test).

## Survey showcase

C5 compares real UDP deliveries over the same parallel survey traces with v2 replay and the analytical acoustic path model. Each configuration received 3 of 3 UDP records with 0.1 s propagation delay. The independent link budgets agree with measured per-frame SNIR, 40.0 in the imported run and 516.5264 in the analytical run. The committed fixture is byte-identical to the output of the C1 dataset generator. Both runs also passed with feature-generated exclusions for Power, JANUS, acoustic PER, optical, AIS and VDES NED packages using the linked debug library. The isolated Cmdenv logs and results are under `/tmp/inet-u11-showcase-runs.Ra2fHIgL` and `/tmp/inet-u11-showcase-profile.j2tIcJCt`. See the [showcase and verifier](../../../../../showcases/acousticmobilereplay/README.md).

## Optional time interpolation

The version 2 reader and offline validator accept a list of qualified
adjacent intervals per directed link. Exact knots, unlisted intervals and
configurations with interpolation disabled keep hold-last behavior.
An interpolated arrival owns its effective snapshot until its communication
cache entry is reclaimed. Held samples refer to the immutable dataset.
The dimensional analog model passes the cached arrival to the path-loss
calculation, which takes the gain from the snapshot that supplied the
arrival delay. This keeps both calculations tied to departure even if the
first power query happens after a track or snapshot boundary.

The module fixture enables interpolation for `a` to `b` in (5,10) s.
A 7.5 s departure arrives at 7.6 s and measures 60 pW. A 9.98 s
departure arrives at 10.06016 s and measures 79.84 pW even though the
receiver's first gain query is after the 10 s knot. A departure at the
10 s knot measures the unchanged 80 pW. The test also checks that the
retention cache empties. The dataset checks cover absolute half-tick
ties in both directions and reject duplicate and nonadjacent intervals
and an interval with a zero-gain endpoint. See the [runtime fixture](../../../../../tests/module/ImportedAcousticMobile_1.test)
and [dataset checks](../../../../../tests/unit/AcousticMobileDataset_1.test).

Debug and release builds passed. Seven focused native debug test files
and 34 Python tests passed. The existing Imported and Analytical
showcase runs each delivered three of three records in both build modes,
and their delay and SNIR matched the documented hold-last results.
The native suite, both showcase runs and the Power-disabled U15 comparison
are recorded under `/opt/workspace-opt/inet-maritime-followon.fLb3cP/`.

A one-process-per-size sweep ran on Python 3.14 using two directed links, evenly spaced one-second knots and two frequency rows per knot. GNU time reported peak RSS of 22,204 KiB for 100 groups, 23,268 KiB for 1,000 groups and 36,120 KiB for 10,000 groups. The corresponding wall times were 0.07, 0.13 and 0.64 s. The input byte cap limits serialized files. These measurements include the interpreter and parser allocations. The run inputs are under `/tmp/tmp.KORjxEK1KS`.

## Synthetic imported PER composition

The `AcousticChannelImportPer` feature makes `ImportedAcousticPerMedium`
available to NED configurations. It uses the v2 trajectory-bound
configuration of `ImportedAcousticRadioMedium` with the C++
`AcousticPerMedium` implementation. Use it with paired
`AcousticPerRadio` modules and synthetic profile metadata and tables.
The medium owns the whole-frame completion decision.
[NED medium](../../../../../src/inet/physicallayer/wireless/acousticimportper/ImportedAcousticPerMedium.ned) ·
[Complete configuration and controls](../../../../../tests/module/ImportedAcousticPer_1.test).

Set `datasetDirectory` to the verified v2 dataset and
`endpointBindings` to the dataset IDs and relative paths of the paired
radios. Bind each radio's `MobileAcousticMobility` to the corresponding
endpoint and the medium's `channelData` submodule. The medium uses
hold-last replay by default. Set `interpolateSnapshots` to true to use
the qualified intervals declared by the dataset.

On the hashed tracks, the wanted 10 ms frame departs at 9.98 s and
arrives from 10.100 to 10.110 s with 40 pW. The snapshot changes at
10 s, before the gain is first needed for reception. A late frame
departs at 10.022 s and arrives from 10.102 to 10.112 s with 80 pW.
With 1 pW background noise, the wanted frame's mean SNIR under overlap
is `0.2 × 40 + 0.8 × (40 / 81)`, about 8.395. The packet's mean SNIR
matches this value.

The zero-PER and one-PER cases each recorded one attempt and used no
random draws. The overlapping case recorded one attempt and used one
draw at a synthetic PER of 0.5. An early query could not obtain a
decision, and two queries after eligible completion returned the cached
outcome. Changing the receiver to transmit mode before completion or
sending an incompatible profile yielded zero attempts and draws.

The interpolation control sends the same 10 ms frame at 9.98 s and
receives it from 10.06016 to 10.07016 s with interpolated power of
79.84 pW. The zero-PER receiver commits one attempt with zero draws.
The six-case composition fixture and the separate PER receiver and
mobile replay fixtures passed in debug and release. The separate
fixtures also passed with the combined medium's NED package excluded.
An independent release build with `AcousticChannelImportPer` as its
sole requested feature root passed all three fixtures using the
generated NED exclusions. Build and results are in
`/opt/workspace-opt/inet-u11-feature-only.yMA6XN/`.
This qualifies synthetic replay. Empirical PER with moving replay
still needs matched trials and a qualified motion-conditioned
calibration domain.
