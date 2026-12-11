# Effective acoustic channel dataset version 1

> **Kind:** decision · **Status:** draft · **Seal:** none · **Owns:** — · **Stands on:** [U3 channel plan](../../../../../plan/pending/u3-channel-integration.md)

The v1 dataset describes directed, effective single-path channel samples for
fixed endpoints. The [synthetic fixture](../../../../../examples/acousticchannels/data/synthetic-direct-path/manifest.json)
uses a local Cartesian frame and has no physical calibration. The offline
[validator](../../../../../examples/acousticchannels/scripts/validate_channel_dataset.py)
currently implements the synthetic local-frame subset. Geographic frame
validation requires the U5 coordinate handoff.

## Files and provenance

The dataset directory contains `manifest.json`, `links.csv`, and the input
files named by the manifest's `sources`. JSON must be UTF-8. Reject duplicate
object members at every nesting level after decoding member names. Require the
exact members listed in the [U3 manifest](../../../../../plan/pending/u3-channel-integration.md#21-versioned-offline-dataset-contract-proposed-v1),
with an optional top-level string `description`. Each source has exactly
`name`, `sha256`, and `license`. The source and normalized links hashes
are lowercase SHA-256 digests of the exact file bytes. The offline tool checks
both types of digest. Runtime must check digest syntax and is not required to
recompute the hashes.

The normalized CSV header is exactly
`tx_id,rx_id,time_s,frequency_hz,power_gain,delay_s,delay_spread_s`.
Rows have LF endings and a final newline. Fields contain no leading or
trailing whitespace. Rows are ordered lexicographically by transmitter and
receiver ID, then numerically by time and frequency. The header has no
additional columns. Duplicate keys, blank rows, malformed UTF-8 and unordered
rows are invalid.

## Values and lookup

Endpoint IDs are unique nonempty ASCII strings of letters, digits, underscore
or hyphen. The endpoint set has at least two members and each ordered distinct
pair must have a snapshot at the start of the declared validity interval.
Collocated positions are allowed. A runtime binding must establish the exact
manifest endpoint set and the stationary one-radio-per-endpoint constraints
specified in U3 before any transmission. The offline validator cannot establish
radio bindings.

Manifest validity and delay bounds are decimal strings in seconds. CSV
snapshot times, delays and spreads are decimal text. Parse them as exact
decimal values and convert them to signed 64-bit ticks at the declared
simulation exponent. Reject values that need rounding or overflow at either
the dataset or runtime exponent. Validity is half-open `[start,end)`. A
snapshot is selected at transmission departure using the greatest sample time
at or before departure.

Offline normalization rounds to the nearest target tick with ties to even.
The converter records the signed output-minus-input error and rejects distinct
source times that collapse onto the same tick. The validator's
`normalize_times` helper implements that rule for an ordered sequence.

Every snapshot covers the declared inclusive frequency interval, with unique
ascending samples. Frequency interpolation is linear in power ratio. There is
no frequency extrapolation or implied reciprocal link. Each gain is in
`[0,1]`, nonzero values must survive floating-point conversion, and the
snapshot has one common reference-frequency delay and spread. Delay must be
finite and nonnegative and may not exceed `maxDelayS`. Spread must be finite
and nonnegative when any gain is nonzero. An all-zero snapshot has blank spread
and a finite scheduling placeholder delay. The interpolated gain at the
reference frequency must be nonzero when any sample is nonzero.

For incoherent source taps, power gains add. The first nonzero delay is the
effective delay. Power-weighted RMS spread is
`sqrt(sum(P_i * (delay_i - mean)^2) / sum(P_i))`, where
`mean = sum(P_i * delay_i) / sum(P_i)`. A zero-power set has no physical
first arrival. This reduction does not model phase, delayed interference, or
intersymbol interference.

## Golden synthetic data

The fixture covers `sensor-a`, `buoy-b`, and `listener-c`. At 0 s the
sensor-to-buoy gains are `1e-4` at 9440 Hz and `8e-5` at 13600 Hz, so
the 11520 Hz gain is `9e-5` and delay is 0.1 s. At exactly 10 s the gain
changes to `4.5e-5` at the midpoint and delay becomes 0.12 s. The reverse
buoy-to-sensor midpoint remains `1.8e-4`. The listener-to-sensor pair is
explicitly zero-gain with a 0.1 s nonphysical delay placeholder. Two equal
power taps at 0.1 and 0.12 s have first delay 0.1 s and RMS spread 0.01 s.

The [fixture manifest](../../../../../examples/acousticchannels/data/synthetic-direct-path/manifest.json)
contains the source and CSV checksums. The Python tests check both digest
validation and numerical expectations against independently specified values.
They also check duplicate decoded names, invalid grammar and UTF-8, nested
members, missing pairs, zero-gain spread, gain range, ordering, exact ticks,
runtime resolution, and rejection of collapsed normalized times.

## C++ parser qualification

The installed OMNeT++ 6.5 `readJSON` entry point is implemented in
`src/sim/nedfunctions.cc` through the NED expression parser. The native
[qualification fixture](../../../../../tests/unit/AcousticChannelJsonQualification_1.test)
loaded each JSON file from C++ using `cDynamicExpression`. It accepted an
ordinary object, an unquoted key, a unit-bearing value, `nan`, a line comment,
and a trailing comma. It rejected the tested block comment, duplicate key, escaped duplicate
key, and a valid object whose key uses a Unicode escape. The test passed in
debug mode with OMNeT++ 6.5.0. Its generated output is retained at
`/tmp/inet-channel-json.fc8e5V/AcousticChannelJsonQualification_1/`.

The raw inputs accepted by that entry point do not meet the project's RFC 8259
grammar requirement, and the valid escaped-key input shows it also rejects a
valid JSON representation. The same fixture also uses the nlohmann/json
v3.12.0 parser with an object-key callback. It accepts both valid objects and
rejects all nine invalid object inputs, including decoded duplicate names and
malformed UTF-8. The Python tests use the exact same fixture inputs and report
the same results. The C++ callback uses a separate key set for each nested
object and rejects a duplicate instead of discarding it. The fixture directly
tests the parser, not the complete dataset reader.

The vendored single header is from nlohmann/json tag `v3.12.0`, commit
`55f93686c01528224f448c19128836e7df245f72`. Its SHA-256 is
`aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63`.
The accompanying MIT license has SHA-256
`46a65cffd1ea955132d95a8dd921640714a8d6b537d2e4e482d31145ae95b603`.
The Python validator uses the standard library JSON decoder with an object-pairs
hook for duplicate rejection and a nonfinite-literal rejection hook.
[RFC 8259](https://www.rfc-editor.org/rfc/rfc8259)
