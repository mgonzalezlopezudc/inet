# How quickly must an optical antenna turn?

On the three-observation survey, a 45°/s tracker delivered each
observation optically. A 10°/s tracker fell behind the movement of
the line of sight by 25° at the turn and used acoustic fallback.
Both delivered all three observations.

![Pointing error and actuator energy along the survey track](doc/dynamictracking.png)

*Figure 1. Measured surveyor pointing error and accumulated actuator
energy. Vertical lines mark offers at 1, 4 and 7 s. The logger follows
the same angular motion with its opposing initial orientation.*

## Sampled pointing

The antenna has its own mobility module, separate from the
vehicle's mobility. It shares the vehicle's position but holds its
own three-dimensional orientation. At each sample it measures the
direction to one configured peer. After applying a configurable
heading bias it rotates toward the target by at most the slew
rate times the sample interval.

```mermaid
flowchart LR
    A["🌊 Vehicle pose"] --> C["Target direction"]
    B["📍 Peer pose"] --> C
    C --> D["Heading bias"]
    D --> E["Bound angular step"]
    E --> F["🔦 Antenna pose"]
    E --> G["🔋 Actuator energy"]
    F --> H["Optical PHY"]
```

The default experiment samples every 100 ms. At 45°/s the
maximum step is 4.5°. The 20° beam and receiver cone remain
unchanged. Between samples the antenna holds its last commanded
orientation. Acquisition delay postpones the first movement.
The native optical path-loss function and the geometry availability
estimate both use the actual antenna pose.

Configure `antennaMobilityType = "OpticalTrackingMobility"` on the
optical interface to enable this component. The separate parameter
prevents broad host-mobility wildcard settings from unintentionally
creating antenna mobility modules.

| Tracker profile | Optical observations | Acoustic observations |
|---|---:|---:|
| 45°/s, 100 ms | 3 | 0 |
| 10°/s, 100 ms | 2 | 1 |
| Fixed axes | 2 | 1 |
| Acquire after 4 s | 2 | 1 |
| 25° heading bias | 0 | 3 |
| Slow logger only | 2 | 1 |
| 3 s sample interval | 3 | 0 |
| 2.5 s sample interval | 1 | 2 |

The longer 3 s interval happens to sample a favorable position.
At 4 s the held angle corresponds to the position at 3 s, leaving
approximately 18.435° of error, inside the 20° cone. The 2.5 s
interval samples less favorable positions at 2.5 s and 5 s,
placing the middle and final offers outside the cone. This
illustrates sensitivity to sample timing.

The fast tracker rotates through 45° and back, or π/2 radians,
consuming 0.1571 J per antenna under the chosen coefficient of
0.1 J/rad. This is actuator energy recorded by the mobility
module, independent of the radio's electrical energy storage.
The slower tracker expends less energy but misses the optical
opportunity. This model uses ideal target positions and discrete
actuator steps. It omits target search, mechanical acceleration,
gimbal travel stops, motor idle power and random sensor errors.

## Verification and reproduction

The independent checker computes planar angles directly from the
prescribed track, checks every angular step and accumulated energy,
and verifies the probe exchange and actual observation delivery on
both interfaces. The eight scenarios include zero speed, delayed
acquisition, asymmetric tracking, bias and sampled-angle effects.

All eight cases and 15 earlier hybrid survey cases passed in both
release and debug builds. Four native optical unit and module tests
passed. The existing UDP interface test exposed a configuration
interaction when the antenna mobility type was directly assignable.
The explicit interface parameter restored the existing behavior.
StormAdaptive and OffshoreAdaptive also completed in both builds,
exercising the geometry availability estimate used by the maritime
observation source.
Four invalid configurations were rejected cleanly for zero sample
interval, negative slew rate, negative acquisition delay and
negative actuator cost.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/tracking-$mode" --mode "$mode" \
        --pattern 'underwateroptical/dynamictracking.ini:' --jobs 3 &&
    python3 showcases/underwateroptical/check_dynamictracking.py "/tmp/tracking-$mode" || exit 1
done
python3 showcases/underwateroptical/plot_dynamictracking.py /tmp/tracking-release
```

See the [original hybrid survey](HYBRID.md) for the packet
probe and acoustic fallback mechanism, and [dynamictracking.ini](dynamictracking.ini)
for the antenna settings.
