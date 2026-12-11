# External acoustic channel format qualification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [channel-dataset-v1.md](channel-dataset-v1.md)

## BELLHOP two-dimensional ASCII arrivals

The qualification used [OALIB Acoustics Toolbox commit 8b4682b](https://github.com/oalib-acoustics/Acoustics-Toolbox/tree/8b4682bd719d5d17f5a1c798039d6be8235e3859).
The upstream repository carries GPLv3. The controls were generated
from project-authored synthetic environments. The tool and its MATLAB
reader were used as external references.

The [2D writer](https://github.com/oalib-acoustics/Acoustics-Toolbox/blob/8b4682bd719d5d17f5a1c798039d6be8235e3859/Bellhop/ArrMod.f90#L89)
and [format reader](https://github.com/oalib-acoustics/Acoustics-Toolbox/blob/8b4682bd719d5d17f5a1c798039d6be8235e3859/Matlab/ReadWrite/read_arrivals_asc.m#L24)
identify the leading 2D format tag and frequency in hertz, then counted
arrays for source depths, receiver depths and receiver ranges. Lengths
in the exported file are metres. The environment input range is in
kilometres. Per source depth the export gives a maximum arrival count,
then the arrival count and data for each receiver depth and range.
Each row has amplitude magnitude, phase in degrees, real delay,
imaginary delay, two declination angles and two boundary-bounce
counts. The real delay is in seconds. The
[tool's response constructor](https://github.com/oalib-acoustics/Acoustics-Toolbox/blob/8b4682bd719d5d17f5a1c798039d6be8235e3859/Matlab/delayandsum.m#L130)
uses the imaginary component as a frequency-dependent amplitude
correction.

GNU Fortran 15.2.0 built `misc/libmisc.a` and `Bellhop/bellhop.exe`
with `-O2 -ffree-line-length-none -fallow-argument-mismatch`. The two
controls use a homogeneous 1500 m/s channel, 11520 Hz and one point
source 150 m from the receiver. The single-path input is:

```text
'INET synthetic homogeneous single path'
11520
1
'CVW'
0 0 1000
0 1500 /
1000 1500 /
'A' 0
1000 1500 0 1 0 0 /
1
100 /
1
100 /
1
0.15 /
'AG'
3
-1 1 /
1 1001 0.2
```

Invoke `bellhop.exe direct` with that input saved as `direct.env`.
For the second control, use 10 m as the source and receiver depth,
301 beams and a fan from −15° to 15°. The result includes one
pressure-release surface reflection and the direct ray. The synthetic
inputs, raw observations and stdout are in
`/tmp/inet-u3-integrated.TmadDK/bellhop-probe/`.

| Output | Observed | Independent geometric reference |
| --- | ---: | ---: |
| Direct amplitude magnitude | 0.00666666729 | 0.00666666667 |
| Direct delay (s) | 0.100000001 | 0.100000000 |
| Reflected amplitude magnitude | 0.00660818024 | 0.00660818600 |
| Reflected delay (s) | 0.100884967 | 0.100884973 |
| Incoherent two-ray power gain | 0.00008811249884 | 0.00008811256672 |
| Incoherent two-ray RMS spread (s) | 0.000442465822 | 0.000442469327 |

The reference uses the straight and image-source distances, amplitude
`1 / distance`, delay `distance / 1500` and squared amplitudes as RMS
weights. The direct and reflected phases differ by 180° in this control.
Their phase difference is irrelevant to incoherent power aggregation.

| Artifact | SHA-256 |
| --- | --- |
| `direct.env` | `5abaf7405a85e5abd69ed73a920c20132cfd4e7af608e0502c622b41278aca38` |
| `direct.arr` | `c148b21626e2a435d2fd2544f7f933996f769f791898cb8ad64bd4a25ecb6094` |
| `surface.env` | `95442b3e2d3f5ef262886ca9cd30adebf77fb83e3bae0d9a264f9b42e23dba77` |
| `surface.arr` | `f4ff91f09b173114748e115b429f2db90f9cf3fa6cd5b18d21d11b17799e2b62` |

### Converter verification

The [offline converter](../../../../../examples/acousticchannels/scripts/convert_bellhop.py)
implements the qualified format with explicit producer revision,
ordered endpoints and grid selections. It checks the complete counted
grid, rejects nonzero imaginary delays, and validates geometry,
frequency and time coverage before publishing the version-1 dataset.
It preserves the exact bytes of each input export in the output.

The [example inputs](../../../../../examples/acousticchannels/data/bellhop)
contain the two oracle controls and six complete replay exports. The
checked-in synthetic exports remove trailing spaces from the tool's
text output, retaining every token. To regenerate the six replay
files from `surface.env`, set the carrier on line 2 to 9440, 11520 or
13600 Hz, and the source and receiver depths on lines 11 and 13 to
10 and 12 m for the forward export or 12 and 10 m for the reverse
export. Run each generated environment independently.

Eight focused Python tests passed, including both independent geometric
oracles, malformed exports, direction and band coverage, reference
delay selection, zero gain, overflow of total gain, output preservation
and deterministic publication. Conversion of the raw tool output and
the trimmed fixtures produced identical normalized links CSV bytes,
SHA-256 `21c1b88e70597bff47eaf7cf005c9f1d3e1c3cfaac5d1c421b69854c22dd0fea`.
The 11520 Hz gain was `8.7945023441e-5`, the common delay
`0.100008860` s and the RMS spread `0.000530441` s. The complete
dataset retained both explicit directions at all three frequencies.

An integrated debug run loaded the converted raw exports through
the production C++ importer. One 204-bit packet sent at 1 s between
the mapped stationary radios reached the sink. Its recorded linear
minimum SNIR was 87.945023 with 1 µW sent power and 1 pW in-band
noise. The converted manifest, original tool exports, and runtime
configuration and results are in `/tmp/inet-bellhop-converter.wHwVY5`.

## Watermark measured channels

The [Watermark 1.0 manual, FFI report 16/01378](https://www.ffi.no/en/publications-archive/the-watermark-manual-and-users-guide-version-1.0)
was acquired from the publisher. SHA-256 of the PDF is
`867c0fc1e418c6708f58a505e21e499cc6fe33c6f5b186f4a5a3a647f61f7ace`.
Section 4.1 lists the complex impulse-response matrix `h`, carrier
frequency `fc`, slow-time sampling rate `fs_t`, delay sampling rate
`fs_tau` and mean Doppler shift `V0`. Figure 2.1 establishes that the
NOF1 example places the delay origin near the impulse response
arbitrarily and expresses the figure's powers relative to their peaks.
The published format and figure do not establish an absolute time
origin or a pressure-to-source-level scale for runtime v1.

The member `NOF1_001.mat` from the
[publisher's Watermark 1.0 archive](https://www.ffi.no/en/research/watermark)
was extracted to scratch. Its SHA-256 is
`309f40b0a51f849371768070e526e129c0e06efe2dd81e9984882e668f9a2dd9`.
The 258 × 2048 matrix has a 14 kHz carrier, slow-time sampling at
7.8125 Hz and delay sampling at 16 kHz. A numerical comparison used
the first slow-time row, relative weights from `abs(h)²` and retained
samples at or above the specified relative power threshold. NumPy
centered moments and independent Python raw moments agreed within
`2e-18` s for RMS spread in all three cases.

| Threshold (dB relative to row peak) | Retained delay samples | First retained delay relative to response origin (ms) | RMS spread (ms) |
| ---: | ---: | ---: | ---: |
| −20 | 61 | 2.5625 | 0.951389 |
| −30 | 230 | 2.1250 | 4.740477 |
| −40 | 1168 | 1.6875 | 10.350094 |

### Diagnostic candidate for review

The measured comparison supports an offline diagnostic over a
specific, publicly obtainable archive member. The archive's included
usage guide describes signal benchmarking. The investigation found no
affirmative redistribution permission for the measured member, which
remains in scratch. Preserve the source hash and sample axes, derive
nonnegative relative weights from `abs(h)²`, and require an explicit
threshold recorded with the relative delay and RMS spread. Keep the
diagnostic separate from the runtime reader. An absolute replay
requires documented pressure scale and transmit-time calibration.
The implemented diagnostic and its checks are recorded in
[measured-channel-diagnostic.md](measured-channel-diagnostic.md).

The public [Underwater Acoustic Channel Library](https://uwa-channels.github.io/channels/)
also includes moored deployments. Its [processing paper](https://arxiv.org/html/2609.03207v1#S3)
states that the compressed responses are normalized to unit average
squared norm. The published responses can preserve relative variation
within a record, while an absolute runtime gain still requires an
independent calibration for the chosen link.
