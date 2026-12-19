# When only a reflected acoustic path is available

The [simultaneous multipath experiment](MULTIPATH.md) uses overlapping
direct and reflected ray powers to examine extended receive windows.

A surface reflection added **20.848 ms** to the direct travel time.
A bottom reflection added **104.559 ms**. Even with perfect reflection,
the bottom route delivered only 50.7% of the direct route's signal power
because sound travelled farther through the water.

![Direct, surface and bottom paths drawn to scale](doc/reflection.png)

*Figure 1. Three separate simulations.* The transmitter is 50 m below
the surface and the receiver is 100 m below it. Their horizontal separation
is 300 m. The surface bounce occurs 100 m from the transmitter and the
bottom bounce about 171.43 m from it. Both boundaries are flat.

## Select the route

Use the [reflection configurations](reflection.ini) to model an assumed
blocked direct path. The default `reflection = "none"` keeps the direct
path. This example selects a bottom bounce with half the power retained.

```ini
*.radioMedium.propagation.typename = "AcousticSspPropagation"
*.radioMedium.propagation.profile = "constant"
*.radioMedium.propagation.propagationSpeed = 1500mps
*.radioMedium.propagation.bottomDepth = 250m
*.radioMedium.propagation.reflection = "bottom"
*.radioMedium.propagation.reflectionPower = 0.5
*.radioMedium.pathLoss.typename = "AcousticPathLoss"
```

The [propagation module](../../src/inet/physicallayer/wireless/acoustic/AcousticSspPropagation.cc)
mirrors the transmitter across the selected boundary. The straight
distance from that image to the receiver equals the sum of both legs.
The [path-loss module](../../src/inet/physicallayer/wireless/acoustic/AcousticPathLoss.cc)
applies spreading and Thorp absorption once over this distance, then
multiplies the power by the retained fraction. With Doppler enabled the
image's vertical velocity also reverses. Direct range remains a conservative
upper bound because reflection can only lengthen the path and reduce gain.

## Results

| Route | Retained at boundary | Delay | Minimum SNIR relative to direct | Delivered |
|---|---:|---:|---:|---:|
| Direct | — | 202.758751 ms | 1.000000 | 3/3 |
| Surface | 100% | 223.606798 ms | 0.854010 | 3/3 |
| Surface | 25% | 223.606798 ms | 0.213502 | 3/3 |
| Bottom | 100% | 307.318149 ms | 0.507129 | 3/3 |
| Bottom | 50% | 307.318149 ms | 0.253565 | 3/3 |
| Surface | 0% | No reception | No sample | 0/3 |

SNIR is the signal-to-noise-and-interference ratio. Here the noise is
fixed and there are no other transmissions, so the ratio between runs
also gives the received power ratio. All coefficients are synthetic
sensitivity choices. One arrival is selected per transmission. The model
does not detect blockage, combine simultaneous echoes, change antenna
pointing, model boundary roughness or predict phase cancellation. Use
isotropic antennas and constant speed with both endpoints strictly inside
the water column. [Curved direct rays](RAYS.md) are a separate option.

## Verification

The [checker](check_reflection.py) independently locates the bounce
by equal angles, sums the two leg lengths, then checks radio state
transitions, packet delivery and relative power at 11.52 kHz. All ten
cases passed in release and debug. Reversing the depths and translating
the scene vertically preserved the bottom result. A vertical surface
return took exactly 100 ms. Enabling Doppler at rest preserved the
quarter-power result. Moving reflectors and moving stations were not
part of the comparison.

The seven direct-ray controls and three unit tests for propagation,
path loss and Doppler passed in both builds. Six negative release runs
rejected a linear profile, zero water depth, two out-of-range coefficients,
an incompatible loss module and an endpoint on the surface.

From the repository root with INET active, use fresh output directories.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/reflection-$mode" --mode "$mode" \
        --pattern 'acousticchannels/reflection.ini:' --jobs 3 &&
    python3 showcases/acousticchannels/check_reflection.py "/tmp/reflection-$mode"
done
python3 showcases/acousticchannels/plot_reflection.py
```
