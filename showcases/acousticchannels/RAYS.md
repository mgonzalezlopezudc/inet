# How much does refraction change arrival time?

At 1 km separation and 200 m depth, a direct refracted ray arrived
**128.464 µs earlier** than the straight path in the same water.
Both configurations used a surface speed of 1500 m/s and a gradient
of −0.1 (m/s)/m. The arc travels farther but passes through faster
water. These are synthetic inputs chosen to expose the timing effect.

![Upward and downward circular arcs between equal-depth stations](doc/rays.png)

*Figure 1. Calculated trajectories, with depth exaggerated vertically.*
The upward ray reaches 191.56 m at midrange. Reversing the gradient
moves the midpoint to 208.22 m and changes the speed at both stations.
Only StraightGradient and UpwardRay isolate the effect of path shape.

## What changes in the radio

The existing linear model integrates inverse speed along a straight
segment. With `refract = true`, the [propagation module](../../src/inet/physicallayer/wireless/acoustic/AcousticSspPropagation.cc)
uses a direct circular arc. For endpoint separation D, endpoint speeds
c₁ and c₂, and constant nonzero gradient g, travel time in seconds is

$$
T = \frac{2}{|g|}\operatorname{asinh}\left(\frac{|g|D}{2\sqrt{c_1c_2}}\right).
$$

The zero-gradient limit is D divided by the uniform speed. On a
vertical link the same formula gives the logarithmic integral of
inverse speed. Depth increases downwards from `surfaceZ`.

```mermaid
flowchart LR
    A["📡 Transmission<br/>endpoint positions"] --> B{"Refraction<br/>enabled?"}
    B -->|No| C["Existing straight path"]
    B -->|Yes| D["Check depths, speed<br/>and turning point"]
    D -->|Valid| E["Calculate arc time"]
    D -->|Outside model| F["⚠ Stop with diagnostic"]
    C --> G["Receiver start and end<br/>shift together"]
    E --> G
```

*Figure 2. Timing decision for each arrival.* The receiver position
is sampled when computing the arrival. Transmission duration, endpoint
orientation and the existing path-loss calculation are unchanged.
There is no reflection, multipath interference, moving-receiver
interception or adjustment of gain for focusing. Use this option only
for a linear profile and a positive `bottomDepth`. The simulation stops
if the ray leaves the water column or enters the speed clamp. A rejected
ray does not represent a measured packet loss.

## Timing evidence

| Configuration | Horizontal range | Depths | One-way delay |
|---|---:|---:|---:|
| StraightGradient | 1000 m | 200 → 200 m | 675.675676 ms |
| UpwardRay | 1000 m | 200 → 200 m | 675.547212 ms |
| DownwardRay | 1000 m | 200 → 200 m | 657.776147 ms |
| UniformRay | 1000 m | 200 → 200 m | 666.666667 ms |
| SlantRay | 1000 m | 200 → 400 m | 693.621151 ms |
| ReverseRay | 1000 m | 400 → 200 m | 693.621151 ms |
| VerticalRay | 0 m | 200 → 400 m | 136.056521 ms |

Each [case](rays.ini) sent three 204-bit packets at 1, 6 and 11 s.
The [checker](check_rays.py) matched all 21 receiver starts per build
to the nearest nanosecond and verified delivery 300 ms after each start.
It integrates 16,384 angular intervals along the circle independently
of the closed form, using the logarithmic integral for the vertical case.
The slant cases use horizontal offsets of 600 and 800 m.

The [unit test](../../tests/unit/AcousticSspPropagation_1.test) passed
in release and debug, including coincident points, a shifted surface,
the exact clamp boundary and invalid endpoints and turning points.
Four additional release checks rejected a Munk profile with refraction,
zero bottom depth, a clamped endpoint and a surface crossing.

## Reproduce

From the repository root with INET active, use fresh output directories.
The final command regenerates Figure 1 from the synthetic geometry.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/rays-$mode" --mode "$mode" \
        --pattern 'acousticchannels/rays.ini:' --jobs 3 &&
    python3 showcases/acousticchannels/check_rays.py "/tmp/rays-$mode"
done
python3 showcases/acousticchannels/plot_rays.py
```
