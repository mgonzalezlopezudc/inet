# When echoes overlap a direct acoustic packet

The three rays in this synthetic experiment produced a measured peak
power of **2.361 times the direct-path power**. Their combined receive
window lasted 404.559 ms for a packet transmitted in 300 ms.
An observation sent 350 ms after the first arrived before the last
echo had ended. The first frame's minimum SNIR fell to 0.274, and
the second frame was unavailable for acquisition by the busy receiver.

![Three ray arrivals and their summed power](doc/multipath.png)

*Figure 1. A uses the geometry and ray loss calculation. B shows the
calculated power sum, the measured peak, and the measured packet
indication time. The dotted vertical line marks the earliest arrival
of a following frame sent 350 ms after the first.*

## Physical assumptions and timing

The stationary transmitter sits 50 m below the surface and the
receiver 100 m below it, separated horizontally by 300 m. Water is
250 m deep, the speed of sound is 1,500 m/s, and the data rate
is 1 kbps. Each frame has 96 header bits and 204 payload bits.
Both boundaries are plane reflectors.

```mermaid
flowchart LR
    S["📡 Source"] --> D["Direct ray<br/>202.759 ms"]
    S --> U["Surface reflection<br/>223.607 ms"]
    S --> B["Bottom reflection<br/>307.318 ms"]
    D --> R["Receiver<br/>Sum shifted powers"]
    U --> R
    B --> R
    R --> P["📦 One packet indication<br/>after the last echo"]
```

Each ray's power follows the spreading and Thorp absorption
calculation used for the [single-reflection experiments](REFLECTION.md).
The new medium preserves the separate delays, multiplies each delayed
power function by the boundary coefficient, and adds the powers.
It extends the arrival interval for interference calculations so
a following transmission can overlap a previous echo.

Select the medium in [multipath.ini](multipath.ini).

```ini
*.radioMedium.typename = "AcousticMultipathRadioMedium"
*.radioMedium.propagation.bottomDepth = 250m
*.radioMedium.propagation.surfacePower = 1
*.radioMedium.propagation.bottomPower = 1
```

| Retained surface / bottom power | Delay spread (ms) | Peak SNIR / direct | Minimum SNIR / direct |
|---|---:|---:|---:|
| 0 / 0 | 0 | 1.000 | 1.000 |
| 1 / 0 | 20.848 | 1.854 | 0.854 |
| 0 / 1 | 104.559 | 1.507 | 0.507 |
| 1 / 1 | 104.559 | 2.361 | 0.507 |
| 0.25 / 0.5 | 104.559 | 1.467 | 0.254 |

These are deterministic sensitivity cases. The coefficients are
chosen to expose timing effects. All isolated frames decoded under
the permissive generic receiver. Minimum power over the extended
reception can be lower than direct power even while overlapping
parts are stronger.

The receiver applies its whole-packet SNIR decision to the power sum
over the entire arrival, including the tail. It assumes ideal
incoherent combination and treats all copies of that packet as
signal. Actual underwater modem equalization, phase cancellation,
symbol errors from delayed copies and multiple bounces require
additional models. The current model requires isotropic antennas,
constant sound speed, fixed endpoint poses sampled at departure, no
Doppler or obstacle correction, and delay spread shorter than frame
duration. It rejects total ray gain above one.

## Echo-tail interference

Both observations in EchoNoOverlap decoded when only the direct
ray was present. In EchoTailOverlap the first packet's bottom
echo was still arriving when the next direct ray reached the
receiver. Its minimum SNIR was roughly −5.63 dB, even though its
mean SNIR remained high. The permissive whole-packet receiver
decoded only the first frame. EchoTailMinimum uses a 3 dB minimum
SNIR threshold and marks even that first indication as corrupt.
The sink counts packet indications, so the checker separately
examines the packet error flag.

## Verification

The checker independently constructs the ray delays and path gains,
then partitions time at every ray boundary. It compares minimum,
peak and mean SNIR, acquisition and completion times, payload sizes
and decode outcomes. Reversing station depths and translating
the scene are invariant controls.

All ten configurations and the ten original single-reflection
controls passed in both release and debug builds. Five additional
release probes rejected an out-of-range reflectivity, zero depth,
excessive delay spread, separate reception parts and Doppler
correction. The acoustic package passed the architecture check.

From the activated repository root, use fresh output directories.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/multipath-$mode" --mode "$mode" \
        --pattern 'acousticchannels/multipath.ini:' --jobs 3 &&
    python3 showcases/acousticchannels/check_multipath.py "/tmp/multipath-$mode" || exit 1
done
python3 showcases/acousticchannels/plot_multipath.py /tmp/multipath-release
```
