# Synthetic acoustic channel data

The [synthetic direct-path dataset](data/synthetic-direct-path/manifest.json)
contains three stationary endpoints and six ordered links. Its link values are
illustrative. They are stored in the normalized v1 format described by the
[channel dataset specification](../../doc/project/evidence/model/acoustic/channel-dataset-v1.md).

Run the offline validation from the repository root.

```sh
python3 examples/acousticchannels/scripts/validate_channel_dataset.py \
    examples/acousticchannels/data/synthetic-direct-path
python3 -m unittest discover -s examples/acousticchannels/scripts \
    -p 'test_channel_dataset.py' -v
```

The validator checks both the manifest and CSV against their contents and
verifies hashes of the normalized links and the included raw source fixture.
The synthetic local frame does not require geographic data or GIS libraries.

## Run fixed-endpoint replay

Open `omnetpp.ini` and choose `ImportedDirectPath` for one 204-bit
observation. Choose `TimeIndexedChannel` for three departures at 1, 6 and
11 s. The last departure uses the dataset's 10 s snapshot. The receiver
reports two 100 ms propagation delays followed by 120 ms, and the gain at
11520 Hz changes from `9e-5` to `4.5e-5`.

Choose `FrequencyResolvedChannel` to replay the first observation over
9441–13600 Hz. Set `*.radioMedium.analogModel.attenuateWithCenterFrequency`
to `false` to use ten equal-width cells. Each cell represents the mean
gain computed by integrating the imported profile over that cell.
Center-frequency attenuation is the default. The cell means preserve
band-integrated power for a flat transmitted spectrum and can smooth
narrow features in frequency-local SNIR. See the
[production checks and approximation limits](../../doc/project/evidence/model/acoustic/imported-channel-runtime.md#frequency-resolved-replay).

The medium reads the dataset once. Its binding string associates each
endpoint ID with exactly one stationary radio, including the third
receiver-equipped endpoint that stays off in this example. Set
`initFromDisplayString` and `updateFromDisplayString` to false and use
unity-gain antennas. The transmitter uses the rectangular dimensional
waveform and the receiver has positive finite sensitivity with in-band
background noise. For replay, choose a dataset validity interval and a
maximum frame duration that fit the [time bounds](../../doc/project/evidence/model/acoustic/imported-channel-runtime.md).

The [showcase](../../showcases/acousticchannels/README.md) compares these
replays with an analytical direct-path model at the same endpoint positions.

## Generate synthetic BELLHOP datasets

The generator prepares directed links and runs the pinned lossless point-source
profile offline. The supported geometry uses a flat 1000 m bottom, 1500 m/s
sound speed, depths from 10 to 12 m and horizontal ranges from 100 to 180 m.
It checks direct and surface-reflected arrivals against geometry before writing
the replay files. These are synthetic effective-path datasets.

The executable must match SHA-256
`0bdbe3b62ed0ef920a4c9ce5f3efb0e1f956072a798db74cc5c074ec349520e7`.
This identifies the locally qualified GNU Fortran 15.2 build of OALIB revision
`8b4682bd719d5d17f5a1c798039d6be8235e3859`. A different executable requires
resource-bound and numerical qualification before use. The solver is an
external GPLv3 program and is not included in the generated dataset.
The [solver licence, section 2](https://github.com/oalib-acoustics/Acoustics-Toolbox/blob/8b4682bd719d5d17f5a1c798039d6be8235e3859/LICENSE)
distinguishes running the program from distributing a covered work.
The checked fixtures contain synthetic numerical results from project
inputs. They contain no solver source, executable, or external survey data.
Their source entries use the project's LGPL-3.0-or-later designation.

```sh
out="$(mktemp -d)"
solver="/absolute/path/to/qualified/bellhop.exe"
python3 examples/acousticchannels/scripts/generate-bellhop-inputs.py \
    examples/acousticchannels/data/bellhop/generated-fixed-request.json "$out/inputs"
python3 examples/acousticchannels/scripts/generate-bellhop-dataset.py \
    examples/acousticchannels/data/bellhop/generated-fixed-request.json "$out/fixed" --solver "$solver"
python3 examples/acousticchannels/scripts/generate-bellhop-dataset.py \
    examples/acousticchannels/data/bellhop/generated-moving-request.json "$out/moving" --solver "$solver"
python3 examples/acousticchannels/scripts/validate_channel_dataset.py "$out/fixed/playback"
python3 examples/acousticchannels/scripts/validate_mobile_channel_dataset.py "$out/moving/playback"
```

Use the `playback` directory as the imported medium's dataset directory.
Each bundle retains the request, environment files, raw and staged arrivals,
playback copies and provenance. The v2 request pins trajectory contents by
SHA-256. Changes in position between snapshots use hold-last replay, and the
generator validates geometry at snapshot times.

## Convert BELLHOP arrivals offline

The converter accepts the qualified lossless 2D ASCII point-source
geometric-hat output from the pinned OALIB version. The
[synthetic mapping](data/bellhop/mapping.json) supplies both directed
links for three frequencies at 150 m horizontal range.

```sh
out="$(mktemp -d)"
python3 examples/acousticchannels/scripts/convert_bellhop.py \
    examples/acousticchannels/data/bellhop/mapping.json "$out/dataset"
python3 examples/acousticchannels/scripts/validate_channel_dataset.py "$out/dataset"
```

In the mapping, `producerRevision` and `profile` declare the verified
producer and run type. The arrivals export identifies the 2D format
and grid but carries no proof of the beam, source or transducer choices.
Use only files whose environment settings match the declared profile.
Each input entry names a local `.arr` file, its license, ordered
endpoint IDs, raw departure time as a decimal string, frequency in
hertz, and zero-based source-depth, receiver-depth and receiver-range
indices. The converter checks the selected grid cell against the
scene coordinates and the stated position tolerance. BELLHOP depths
increase downwards from `surfaceZ`; exported ranges are in metres.

Each snapshot needs coverage of both declared band edges and an
explicit export at the reference frequency. The converter derives one
delay and RMS spread at the reference frequency and computes
incoherent power gain independently at each mapped frequency.
For an all-zero snapshot, set `zeroDelayS` on its reference-frequency
entry to the intended placeholder delay. The converter rounds decimal
times with ties to even at the declared resolution and rejects
distinct snapshot times that collapse.

The output directory must be new. It includes the normalized manifest
and CSV, exact copies and hashes of the selected exports, and
`bellhop-provenance.json` with the original selections and their
normalized times. Check the source licenses before sharing the
resulting directory. [Format and validation evidence](../../doc/project/evidence/model/acoustic/external-channel-formats.md)

## Version 2 offline replay fixture

The version 2 tools validate trajectory-associated hold-last datasets with a 1 ns time scale. Generate the synthetic data into a new directory.

```sh
fixture_parent="$(mktemp -d)"
python3 scripts/generate_mobile_channel_fixture.py "$fixture_parent/dataset"
python3 scripts/validate_mobile_channel_dataset.py "$fixture_parent/dataset"
```

The generated dataset contains two parallel BonnMotion tracks, a directed
channel table and a manifest with the file hashes. Each path is 150 m at
departure and the fixture delay is 0.1 s. Run the
[mobile replay showcase](../../showcases/acousticmobilereplay/README.md)
to exercise version 2 through the packet radio.

### Optional time interpolation

Hold-last remains the default. To interpolate, enable
`ImportedAcousticRadioMedium.interpolateSnapshots` together with
`mobileReplay`. Add an `interpolationIntervals` array to the version 2
manifest. For example, a qualified interval between existing knots at 5 s
and 10 s for the directed path from `a` to `b` has this entry.

```json
{"txId": "a", "rxId": "b", "leftTimeSeconds": "5", "rightTimeSeconds": "10"}
```

List only intervals whose adjacent knots share a frequency grid and have
positive gain at the reference frequency. Each strict interior departure
uses linear gain in power and linear delay rounded to the nearest
simulation tick, with ties to even. The exact knots and other departures
use the stored hold-last samples. The selected gain and delay belong to
one packet arrival and remain fixed through reception. Delay spread is
available at stored samples only and has no effect on packet reception.
