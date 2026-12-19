# How local noise changes two identical links

The eastern receiver experienced **5 times ambient noise** while the
western receiver experienced **1.8 times ambient**. Both were 100 m
from the transmitter. A brief increase during the second packet raised
the factors to 15 and 5.4. All packets arrived, so the comparison shows
a reduction in signal quality without a delivery failure.

```mermaid
flowchart LR
    W["🎧 West · x = −100 m<br/>1.8 × ambient"]
    T["📡 Sensor · x = 0 m<br/>204 bits every 5 s"]
    E["🎧 East · x = 100 m<br/>5 × ambient"]
    N["🔊 Noise source<br/>x = 100 m"]
    T -->|100 m| W
    T -->|100 m| E
    N -.->|"200 m · adds 0.8"| W
    N -.->|"0 m · adds 4"| E
```

*Figure 1. NoiseLocal at 50 m depth.* Solid arrows show packet
transmission and dashed arrows show noise contributions. The noise
source is a location in the medium, with no network interface.

## Configure a source

```ini
*.radioMedium.backgroundNoise.typename = "AcousticBackgroundNoise"
*.radioMedium.backgroundNoise.noiseSources = "100 0 -50 100 4"
*.radioMedium.backgroundNoise.scaleSchedule = "0 1 6.2 3 6.3 1"
```

Each group of five values specifies x, y, z and a positive half-power
radius in metres, followed by the excess power at the center relative
to ambient. For range r, radius R and excess E, the source adds
**E / (1 + (r/R)²)** times ambient. The radius halves the excess
component alone. At 100 m below the east receiver, the same source
therefore gives 1 + 4/2 = 3 times ambient.

The model sums the contributions at the start position of each
listening interval. The existing time schedule multiplies the combined
spectrum and can change within a packet. An empty source list preserves
the original model. A display query without a receiver uses the ambient
spectrum with its time schedule. The spatial curve is a synthetic
sensitivity model. It assumes all sources share the ambient spectral
shape and omits propagation delay, shadowing and movement during reception.

## Results and checks

The [six cases](noise.ini) use one transmitter and two receivers.
The checker divides the ambient minimum signal-to-noise-and-interference
ratio (SNIR) by each observed minimum SNIR. Signal power is the same at
both stations, with no other transmissions, so the ratio gives the noise
factor. Each cell lists the three observations in order.

| Configuration | West | East |
|---|---|---|
| NoiseAmbient | 1, 1, 1 | 1, 1, 1 |
| NoiseZero | 1, 1, 1 | 1, 1, 1 |
| NoiseLocal | 1.8, 1.8, 1.8 | 5, 5, 5 |
| NoiseDepth | 1.667, 1.667, 1.667 | 3, 3, 3 |
| NoisePair | 5.8, 5.8, 5.8 | 5.8, 5.8, 5.8 |
| NoisePulse | 1.8, 5.4, 1.8 | 5, 15, 5 |

The initial comparison failed because the receiver detected a busy
channel before transmission at the default −85 dBm threshold. All six
cases use −70 dBm to keep the selected background below that threshold.
The second reception runs from 6.066666667 to 6.366666667 s. Its minimum
SNIR captures the pulse from 6.2 to 6.3 s despite both packet boundaries
falling outside the pulse.

All six cases passed in release and debug, including 36 packet deliveries
per build. The existing acoustic background grid unit test passed in both
modes. Release initialization rejected an incomplete group, zero radius,
negative excess and a nonfinite coordinate.

Run from the repository root with INET active and fresh output directories.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/spatial-$mode" --mode "$mode" \
        --pattern 'acousticchannels/noise.ini:' --jobs 3 &&
    python3 showcases/acousticchannels/check_noise.py "/tmp/spatial-$mode"
done
```
