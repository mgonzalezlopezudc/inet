# Check acoustic reception evidence before decoding

The existing inventory cannot support an empirical packet error rate (PER)
table for the 64-bit JANUS baseline. A qualification run can reject a study
before anyone opens the decode outcomes. It never fits a table, rewrites a
simulation profile or authorizes use of a recording.

Run these commands from this directory with Python 3.

```sh
python3 qualify.py bound 80
python3 -m unittest -v
```

The first command deliberately exits with status 1. Even if all 80 cycles
were independent, just 32 would be held out. With three predefined bins the
best simultaneous half-width is 0.2735. Tolerance 0.10 requires at least
240 equally represented independent holdout groups **in each bin**. More
receivers on the same cycle cannot provide that independence. See the
[recording inventory](../../../doc/project/evidence/model/acoustic/empirical-per-qualification.md)
and [design and bounds](../../../plan/pending/maritime-next-five.md#6-p--empirical-acoustic-reception-profile).

## Check a new inventory

Freeze one rights-cleared collection before decoding. Resolve aliases,
assign every correlated acquisition to a single group, and record one row
for every scheduled source, offer and receiver combination. The offer ID
must be unique within its source, even across groups. Keep all receivers
of a transmission in the same group. Preserve the waveform identity,
clock evidence, sample offsets, archive hashes and supporting references
in a separate, access-controlled acquisition manifest.

The following inventory illustrates the CSV format with synthetic inputs.
It is intentionally too small to pass.

```csv
group,source,receiver,offer,profile,eligible,linearSnir,reason
cycle1,tx1,rx1,offer1,synthetic-64,yes,10,
cycle1,tx1,rx2,offer1,synthetic-64,no,,receiver switched off
```

Use the [receiver attempt decision](../../../src/inet/physicallayer/wireless/acousticper/AcousticPerReceiver.cc)
for eligibility. Every eligible row must include a finite positive
whole-frame linear signal-to-noise-and-interference ratio (SNIR) computed
independently of detection. A missed detection still needs a row. A
linear ratio of 10 becomes 10 dB. Zero cannot be represented on this
finite dB grid. Ineligible rows need an independent exclusion reason and
an empty statistic. Unknown classifications and missing values block
screening.

Prepare a JSON design with the fields below. Replace the digest with the
hexadecimal SHA-256 of the exact inventory bytes. For a real candidate,
set `kind` to `candidate`, replace each fixture description with an
evidence reference, and fix the edges before inspecting outcomes.

```json
{
  "kind": "synthetic",
  "collection": "control",
  "profile": "synthetic-64",
  "license": "fixture",
  "groupDefinition": "one independent simulated cycle",
  "eligibilityRule": "receiver on and eligible for whole frame",
  "decoderVersion": "fixture",
  "waveformReference": "synthetic exercise only",
  "clockAlignment": "simulation time",
  "statistic": "mean",
  "edgesDb": [-5, 5, 15, 25],
  "scheduledAttempts": 2,
  "inventorySha256": "replace-with-the-inventory-digest"
}
```

```sh
python3 qualify.py screen design.json inventory.csv > support.json
```

The tool accepts `mean` and `min` as used by
[JanusPerRadio](../../../src/inet/physicallayer/wireless/janusper/JanusPerRadio.ned).
It sorts the groups by SHA-256 of the UTF-8 collection ID, a zero byte and
the group ID. The first 60%, rounded down, go to calibration. The rest
go to holdout. Each full calibration bin includes the left edge, with the
last bin also including the right edge. Holdout coverage is clipped to the
closed first-to-last midpoint interval. Counts outside it are reported
separately. The report includes input, script and split hashes to archive
with the frozen design.

The exit statuses are 0 for sufficient numerical support, 1 for insufficient
support and 2 for invalid input. A status of 0 leaves rights, physical
group independence, frame identity, decoder validation, timing alignment
and representativeness for independent review. It cannot establish
equivalence without separately evaluated outcomes. The current
[profile reader](../../../src/inet/physicallayer/wireless/acousticper/AcousticPerProfile.cc)
requires stationary additive white Gaussian noise. Field multipath
measurements cannot be given that label to bypass the restriction.

## Evaluate a screened collection

After freezing the design and passing the pre-decode screen, provide a CSV
containing `group,source,receiver,offer,decoded`. Each eligible receiver
attempt must appear exactly once, including missed detections. Use `1`
for a decoded frame and `0` for a failed or missed frame.

```sh
python3 evaluate.py design.json inventory.csv outcomes.csv > evaluation.json
python3 -m unittest -v test_evaluate testqualify
```

The evaluator rejects insufficient support, unknown outcomes and incomplete
or repeated identities. It fits packet error rates in the fixed calibration
bins, interpolates between their centres and reports the held-out Brier
score and independent group count. Multiple attempts in one group each
contribute to the score, so it is an attempt-weighted metric. Group
independence and rights still require external evidence. The score is a
diagnostic and does not by itself establish accuracy or qualify a profile
for an INET receiver. The supplied tests use synthetic outcomes.
