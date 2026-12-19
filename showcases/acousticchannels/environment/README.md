# Synthetic environment preparation

Run `python3 prepare.py example.json /tmp/environment-replay` from this directory. The output directory must not exist. `manifest.json`, tracks and `links.csv` form a version-2 acoustic replay dataset validated by the existing mobile dataset validator. Copy the contents of `optical-availability.txt` into `MarineObservationSource.opticalAvailability`. Empty output means no availability; the source currently requires at least one interval, so do not configure the dual-bearer mode in that case. `noise.csv` lists independent received noise powers summed in watts; it is a diagnostic input for a separately configured noise model, not consumed by acoustic replay.

All inputs and the example are synthetic, not measurements or calibrated modem performance. Coordinates are scene-local metres, z positive upwards, with a flat surface at zero and flat bottom at negative bottom depth. Sampled endpoint tracks are linearly interpolated by the mobility model, while channel snapshots and optical readiness are held from each sample until the next sample. The final sample ends the validity interval. This approximation cannot detect events between samples. Keep packet duration and snapshot age within the generated manifest bounds.

Heading and pitch, including deterministic jitter offsets, define the transmitter axis and receiver outward normal in degrees. Extinction is a user-provided per-metre coefficient representing turbidity and other losses; occlusion is a sampled Boolean. The optical calculation follows the existing geometric far-field approximation and sensitivity threshold. It predicts availability, not actual delivery, interference or packet reception. Ensure the source, radios and optical PHY use matching positions, orientations and parameters.

The acoustic approximation integrates sound speed and projected current along straight direct, surface-image and bottom-image paths, uses specified power reflection coefficients, inverse-square spreading and exponential absorption, then sums path powers incoherently and records first delay and RMS delay spread. Temperature and salinity are recorded inputs; sound speed is supplied explicitly and is not derived from them. The same attenuation is used at every frequency. This model does not trace refraction, phase, bottom slope or waveforms. Use the existing BELLHOP preparation workflow for refracted arrivals and compare under matching inputs. Noise powers are assumed independent and already referred to the receiver bandwidth; no spectral conversion or propagation is performed.

An individual sample can supply an `ocean` object containing `layers`,
`reflectionPower` and `absorptionPerM`. It replaces these values for that
sample until the next sample. The bottom depth remains global. This permits
varying the supplied sound speed, temperature, salinity, currents, attenuation
and reflection coefficients. Temperature and salinity do not automatically
change sound speed. Both reflection values are power coefficients that the
user supplies for the chosen surface and bottom conditions.

## Time-varying receiver noise in INET

[Spatial noise sources](../NOISE.md) can be combined with this schedule.
Their positions and half-power radii are configured separately from the
prepared noise file.

`AcousticBackgroundNoise.scaleSchedule` accepts time and multiplier pairs,
starting at zero. The analytical spectrum is multiplied by the most recent
factor. The noise function preserves transitions that occur during a
listening interval. An empty schedule retains the original stationary model.
For example, the following raises background power by 1000 between 3 s and
6 s.

```ini
*.acousticMedium.backgroundNoise.typename = "AcousticBackgroundNoise"
*.acousticMedium.backgroundNoise.scaleSchedule = "0 1 3 1000 6 1"
```

Convert the prepared noise file using a known reference power integrated
over the receiver's band.

```sh
python3 noise_schedule.py /tmp/environment-replay/noise.csv --reference-w 1e-12
```

Use the printed INI entries with the same shipping and wind settings used
to calculate the reference. The conversion assumes the noise retains the
analytical spectrum's shape. The input powers and reference must share
bandwidth and power conventions. This is a uniform isotropic field, so it
does not model location-dependent shipping.

A seed-zero tutorial Step1 check delivered all three packets with a constant
factor of one. Raising the factor to `1e15` from 3 to 6 s caused the middle
packet to be lost. Both release and debug libraries produced 3/3 and 2/3.
The multiplier is an exaggerated test stimulus and is not an ocean noise
estimate.

## Reuse a qualified BELLHOP dataset

```sh
python3 bellhop_cache.py /path/to/generated-moving-request.json /tmp/bellhop-cache \
  --solver /absolute/path/to/qualified/bellhop.exe
```

The command prints the validated `playback` directory for the imported
channel. The key covers the request, qualified executable and generator
scripts. The existing generator verifies pinned tracks before lookup. A hit
is revalidated with the existing bundle verifier and its request and solver
provenance checked. The exact qualified solver remains necessary on a hit.
An unavailable or unqualified executable is rejected. Cache tests use a
mock solver and verifier. A real cache generation requires the separately
qualified external executable described in the
[BELLHOP workflow](../../../examples/acousticchannels/README.md).

## Explore motion, noise and optical fallback

`link_study.py` examines the same sample file before preparing an INET replay.
It outputs sampled received power-to-noise ratio, an approximate narrowband
Doppler shift, delay spread in symbol times and a bearer recommendation.

```sh
python3 link_study.py example.json /tmp/link-study.json --bitrate 10 \
  --frequency 15000 --transmit-w 1 --snr-threshold 10 --max-age 5
python3 -m unittest -v test_link_study test_prepare
```

The acoustic feasibility rule compares the specified linear SNR threshold
and requires RMS delay spread of at most one symbol. It does not predict
packet errors or equalizer performance. Doppler is the first-order
`-frequency * radialSpeed / soundSpeed` approximation. Radial speed comes
from consecutive sampled ranges, with sound speed from the deeper endpoint's
layer. A positive radial speed indicates separation. Transmit power and
receiver noise are comparable only when they use the same power reference
as the replay gain.

The optical choice requires availability at the current and next sample.
The next sample stands in for a perfect one-interval forecast. It is not
available to an actual online controller unless supplied independently.
The acoustic fallback is chosen only if the analytical feasibility rule
passes. These results are planning diagnostics and do not alter the INET
PHY, noise model, MAC, modem state or battery. Sampled occlusion, currents,
power and thresholds remain scenario inputs. The output must be given a new
path and can be compared with the simulation captures produced using
`prepare.py`.

```mermaid
flowchart LR
    A["🌊 Sampled environment"] --> B["🔊 Ray delay and noise"]
    A --> C["💡 Optical geometry"]
    B --> D["Acoustic feasibility"]
    C --> E["One-sample forecast"]
    D --> F["Bearer recommendation"]
    E --> F
    A --> G["INET replay preparation"]
```

## Negotiation and magnetic induction estimates

For native packet experiments see [optical probes with acoustic fallback](../../underwateroptical/HYBRID.md)
and [coaxial magnetic induction](../INDUCTION.md).

```sh
python3 hybrid.py negotiate /tmp/link-study.json --setup-s 2
python3 hybrid.py induction --tx-radius-m 1 --rx-radius-m 0.01 \
  --distance-m 2 --tx-turns 1 --rx-turns 1 --frequency-hz 1000 \
  --current-rms-a 1 --load-ohm 10
```

The negotiation calculation starts setup when an optical link becomes
available. It selects optical only when a later sample is still available
and the setup time has elapsed. A loss resets setup. Until it completes,
the decision uses acoustic when feasible. Detection is sampled and no
message exchange, energy use or INET MAC state is represented.

The induction calculation uses the axial field of a circular transmitting
loop, a small coaxial receiving loop and an ideal resistive load. The receiver
loop radius must be at most one tenth of the distance from the source loop
to the field point. The estimate ignores conductive-medium attenuation,
coil impedance, matching losses, noise and other orientations. The result is
an ideal open-circuit voltage and illustrative load power. It is not a
magnetic modem or a prediction of achievable range.
