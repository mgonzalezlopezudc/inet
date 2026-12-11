# Watermark relative-delay diagnostic

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [external channel format qualification](external-channel-formats.md)

The optional offline converter reads a user-supplied Watermark 1.0 MAT file
with the qualified `h`, `fc`, `fs_t` and `fs_tau` fields. It emits one CSV
row per slow-time sample with the carrier frequency, first retained sample
delay, RMS delay spread, per-row peak-power normalization, explicit threshold,
retained sample count, both sample rates and SHA-256 of the bytes actually
read. The threshold is inclusive and must be finite and at most 0 dB. It
rejects an empty or nonfinite response, a zero-energy row, missing or invalid
axes, an unrepresentably small threshold, and an output path equal to the
input. It validates every row before replacing the output. NumPy and SciPy
are needed only for these offline tools.

For each row, relative weights are `abs(h[k])² / max(abs(h)²)` and retained
weights meet `weight >= 10^(threshold_dB/10)`. Delay is `k/fs_tau` relative
to the response origin; slow time is row index divided by `fs_t`. The RMS is
the square root of the weighted centered second moment of retained delays.
It is a threshold-dependent descriptive statistic, not an absolute path
delay, calibrated transmission loss, coherent multipath replay or PER. The
carrier field is the supplied carrier, not a claim that the response has
independent measurements at every frequency. No runtime manifest or input
archive member is included.

The tests in `test_convert_measured_channel.py` use a generated two-tap MAT
file: taps with powers 1 and 9 at 0 and 2 ms yield 0.6 ms RMS; changing the
threshold to 0 dB leaves the second tap and zero spread. They also check time
rows, source hash, invalid inputs, preservation of existing output, and a
modified result rejected by the independent checker. The four tests passed
with NumPy 2.5.5 and SciPy 1.18.1.

The publisher's unmodified `NOF1_001.mat` is not redistributed. Its SHA-256
is `309f40b0a51f849371768070e526e129c0e06efe2dd81e9984882e668f9a2dd9`;
its qualified axes are 258 slow-time rows, 2048 delay samples, 14 kHz
carrier, 7.8125 Hz slow-time sampling and 16 kHz delay sampling. Use a
separately obtained file and an explicit threshold, for example:

```sh
python3 examples/acousticchannels/scripts/convert_measured_channel.py \
  --input /path/to/NOF1_001.mat --output /tmp/nof1-diagnostic.csv --threshold-db -30
python3 examples/acousticchannels/scripts/validate_measured_diagnostic.py \
  --input /path/to/NOF1_001.mat --diagnostic /tmp/nof1-diagnostic.csv
```

The independent checker uses scalar squared magnitudes and raw first and
second moments, rather than the converter's normalized centered moments. All
258 rows agreed at each of −20, −30 and −40 dB, with maximum RMS differences
of 3.04e-18, 2.60e-18 and 5.20e-18 s respectively. The first row retained
61, 230 and 1168 samples and produced RMS spreads of 0.951389, 4.740477 and
10.350094 ms. The corresponding first retained delays relative to response
origin were 2.5625, 2.1250 and 1.6875 ms. The thresholds materially change
the result, and neither threshold nor source sampling resolves the unknown
absolute transmit-time origin or acoustic amplitude scale.
