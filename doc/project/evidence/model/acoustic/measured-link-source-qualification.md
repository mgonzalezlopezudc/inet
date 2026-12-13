# Measured link source qualification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [Maritime external evidence](maritime-external-evidence-screening.md)

The Lake Travis recordings support a reproducible waveform diagnostic
with known transmitted symbols and receiver-side timing. Their metadata
also identifies the position and motion of the platform at each recorded
block. Calibration for the INET acoustic and optical receivers and
absolute moving-channel replay still requires additional measurements.

## Lake Travis waveform and position evidence

The University of Texas Applied Research Laboratories collected
five-hydrophone passband recordings for 18 signal types in Lake Travis.
The acquisition guide describes 62.5 kHz single-carrier test blocks and
probes, transmitter gain settings, and receiver array geometry.
Its twenty-second acquisition groups contain repeated blocks. Treat
repeats and receiver elements from the same acquisition as dependent
when partitioning a decoder experiment. [Dataset and use terms](https://signal.ece.utexas.edu/~bevans/underwater/datasets/) ·
[Acquisition and data guide, pp. 2–6](https://signal.ece.utexas.edu/~bevans/underwater/datasets/ARLUT_01_doc_01.pdf).

The archives responded with HTTP 200 and their full lengths to byte
range requests. Reading only the first 4 MiB from each of Parts A and
C yielded the three complete MAT members below. Their local ZIP
records gave the compressed lengths and CRC-32 values, which were
checked during decompression. No full archive download was required.

| Archive and member basename | SHA-256 | Checked contents |
|---|---|---|
| A, `annotations.mat` | `1f13f999c71da5e690f0117baca48bb1452ee4d4617c3ab9839b46f820ea99b9` | 2,091 distinct block records and 18 signal descriptions |
| A, `ARLUT01_P01_R001_B03.mat` | `6f9a0a155c99033ba347ea47c9102ff6c71659814254f359a18fab613d705f6e` | Docked acquisition at 15.36 m, 142,429 samples on each of five elements, 4,096 reference QPSK symbols |
| C, `ARLUT01_P07_R001_B02.mat` | `89f5296a1b2009a7e584a0755ac07b206352bdf04ef32ccb471063aee308c7f3` | Free-floating position group at 1,220.78 m, 142,429 samples on each of five elements, 4,096 reference BPSK symbols |

Within the annotation index, the towing position (9) has 235
block timestamps, 84 distinct transmitter GPS pairs, one receiver GPS
pair, and approximate recorded ranges of 73.06–266.53 m. The
vertical-motion position (8) has 214 annotated blocks split evenly
between the two motion rates identified in the metadata. These are
position references associated with recorded blocks. The data guide
does not specify a common transmitter and receiver clock for the
block times or a synchronized acoustic-source depth trajectory.

Both inspected waveforms have a 25 ms upsweep over 15.625 kHz at a
200 kHz sampling rate. With the metadata's `leader` at sample 20,000
and a ±10 ms search, the upsweep correlations peaked at samples
19,990–20,009 for the docked block and 19,432–20,164 for the
free-floating position group. The matched upsweep's peak magnitude
exceeded the same-band downsweep control by at least 15.9× on every
element of the docked block and 3.3× on every element of the
free-floating group. Peak coordinates refer to each file's sample
origin and to the strongest matched return in the search window.
They establish a within-record waveform check with a negative control.

### Receiver calibration and replay boundaries

For U2 and U7, the archive supports evaluating a specified test-waveform
decoder against the known symbol sequences. The two inspected
modulations and their acquisition mode differ from JANUS and WHOI
Rate 0. The archive index associates metadata with files already
segmented into recorded blocks. It does not provide an independently
timed ledger of every on-air offer with windows for undetected
attempts, or an SNIR statistic matched to the simulated receiver.
Calibration of either current profile still needs the exact waveform
and mode, independently enumerated offers, and the declared statistic.
[Acoustic receiver profile qualification](modem-profile-qualification.md).

For U3 and U11, the recordings support researching relative arrival
structure and Doppler against the published acquisition geometry.
Assigning an absolute propagation delay requires tying each
transmit probe epoch to the receive sample clock. Numeric acoustic
gain also needs a calibrated corresponding transmit reference and
receive sensitivity and electronics gain for the specific acquisition.
The approximate geometry, relative transmit settings and peak
magnitudes give useful controls for that work. A runtime v2 replay
would additionally require compatible frequency coverage and
time-bound source and receiver tracks at packet departure. This check
establishes none of those absolute quantities, so it produces no
runtime manifest. [Moving-channel data contract](mobile-channel-design.md).

### Reproduce the bounded waveform check

Run the following in a scratch directory with NumPy and SciPy.
The local record reader stops at the last complete member in each
prefix. Use the files through the university's usage terms.

```python
from hashlib import sha256
from io import BytesIO
from pathlib import PurePosixPath
from struct import unpack_from
from urllib.request import urlopen
from zlib import crc32, decompress

import numpy as np
from scipy.io import loadmat
from scipy.signal import correlate

base = "https://signal.ece.utexas.edu/~bevans/underwater/datasets/"
needed = {
    "annotations.mat",
    "ARLUT01_P01_R001_B03.mat",
    "ARLUT01_P07_R001_B02.mat",
}
records = {}
for part in ("A", "C"):
    with urlopen(f"{base}ARLUT_01_part{part}_01.zip", timeout=30) as response:
        prefix = response.read(4 * 1024 * 1024)
    position = 0
    while prefix[position:position + 4] == b"PK\x03\x04":
        header = unpack_from("<IHHHHHIIIHH", prefix, position)
        flags, method = header[2:4]
        checksum, compressed_size, size, name_size, extra_size = header[6:]
        name_start = position + 30
        name = PurePosixPath(prefix[name_start:name_start + name_size].decode()).name
        start = name_start + name_size + extra_size
        position = start + compressed_size
        if position > len(prefix):
            break
        if name in needed:
            assert flags == 0 and method == 8
            data = decompress(prefix[start:position], -15)
            assert len(data) == size and crc32(data) == checksum
            records[name] = loadmat(BytesIO(data), simplify_cells=True)
            print(name, sha256(data).hexdigest())

index = records.pop("annotations.mat")
blocks = index["dStructs"]
print(len(blocks), len({record["time"] for record in blocks}), len(index["contents"]))
tow = [record for record in blocks if record["position"] == 9]
print(len(tow), len({(record["gpsLat"], record["gpsLng"]) for record in tow}))
print(min(record["range"] for record in tow), max(record["range"] for record in tow))
for name, record in sorted(records.items()):
    metadata = record["dStruct"]
    content = metadata["content"]
    rate = content["fSamp"]
    centre = content["fCenter"]
    bandwidth = content["lfmBW"]
    duration = content["lfmDur"]
    time = np.arange(round(rate * duration)) / rate
    start = metadata["leader"] - round(rate * 0.01)
    stop = metadata["leader"] + round(rate * 0.01)
    window = record["A"][start:stop + len(time) - 1].astype(float)
    responses = []
    for sign in (1, -1):
        phase = (centre - sign * bandwidth / 2) * time
        phase += sign * bandwidth * time**2 / (2 * duration)
        probe = np.exp(2j * np.pi * phase)
        responses.append(np.stack([
            abs(correlate(element, probe, mode="valid"))
            for element in window.T
        ]))
    up, down = responses
    print(name, start + np.argmax(up, axis=1))
    print("minimum peak ratio", min(up.max(axis=1) / down.max(axis=1)))
```

## Micromodem switching evidence

WHOI's assembly drawing scopes the steady-state figures to the
250029 assembly with a 201005b DSP and 202006 wide-input amplifier.
With appropriate hardware and firmware revisions it reports 0.96 mW
hibernate and 0.82 W idle and receive at 12 V. It gives no transmit
power for a specific transducer and matching network. The original
Micromodem-2 paper reports a boot time below 100 ms and describes a
low-power detector under development. The current hardware page states
that the modem cannot listen for acoustic wakeups in hibernate. Thus
the early boot figure does not identify a measured hibernate-to-Rate-0
receive interval for the 250029 assembly. [Assembly drawing](https://acomms.whoi.edu/wp-content/uploads/sites/20/2014/09/250029b-ASM-Micromodem-2-FSK-with-RFF-Power-Amplifier.pdf#page=1) ·
[Original paper, Table I and §III-B](https://acomms.whoi.edu/wp-content/uploads/sites/20/2014/08/Micromodem2_2010.pdf#page=2) ·
[Current hardware notes](https://acomms.whoi.edu/micro-modem/).

The guide distinguishes the acknowledged hibernate schedule
(`CAHIB`) from an externally triggered wake and the host's later
serial exchange. A bench run can time the wake edge, actual supply
transition and first valid data-frame reception on the same recorded
timebase. Use independently timestamped repeated offers around the
wake edge to bound first receive availability. Capture electrical
voltage and current separately from acoustic output or decoder
statistics. Record the board, firmware, amplifier, power input and
mode with each run. These markers define the needed observations.
No measured transition trace was available for that assembly.
[Hibernate command and acknowledgement](https://acomms.whoi.edu/wp-content/uploads/sites/20/2021/08/Micromodem2-Users-Guide-v1.7.pdf#page=41) ·
[Host wake and logging scenario](https://acomms.whoi.edu/wp-content/uploads/sites/20/2021/08/Micromodem2-Users-Guide-v1.7.pdf#page=122).

## Optical power and packet loss are separate observables

The OptoCOMM sea trial reports packet counts under several levels
of sunlight background at 10 m. Its authors measured optical signal
power at closer distances and estimated that power at 10 m. Table I's
power column reports background illumination. For example, the
reported 10 m signal estimate of −34 dBm is about 0.398 µW, and a
background value of −21 dBm is about 7.94 µW. Both convert with
`10 ** (dBm / 10) * 1e-3` W and refer to different quantities.
The trial reports a dependence on background with the range fixed.
The current INET isolated direct-path receiver commits from collected
signal power and separately rejects overlapping transmissions. Its
reception contract has no ambient-background input. The published
aggregate counts and distance-based signal estimate cannot qualify
a sensitivity setting or a packet-error curve for that receiver.
An independent test needs per-offer measured signal and background
power, detection outcome, geometry and a matching frame and detector
configuration. [OptoCOMM sea trial, Tables I–II and §V-A](https://arpi.unipi.it/bitstream/11568/958765/5/final%20published%20paper.pdf#page=7) ·
[INET optical reception contract](../optical/optical-link-design.md#inet-integration).
