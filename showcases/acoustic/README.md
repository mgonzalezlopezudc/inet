# Analytical acoustic comparison

This showcase sends one abstract packet through a direct-path dimensional
acoustic medium. Run each configuration from this directory after enabling the
analytical acoustic showcase and its dependencies:

```sh
inet -u Cmdenv -c FixedNoise
inet -u Cmdenv -c AmbientNoise
inet -u Cmdenv -c CenterFrequency
inet -u Cmdenv -c FrequencyResolved
```

`FixedNoise` and `AmbientNoise` differ only in the background spectrum. The
latter is the analytical shipping and wind model, with shipping activity 0.5
and wind speed 5 m/s. `CenterFrequency` and `FrequencyResolved` compare the
two attenuation calculations for a 4.16 kHz band centered at 45 kHz and a
10 km path. The latter uses ten frequency intervals. Pairs use identical
transmissions, positions and seeds. The receiver threshold is deliberately low
to make reception observable; the resulting deliveries are not a prediction
of modem performance.

All powers use INET's W and W/Hz contracts. The 12 kHz pair uses the
reference pressure-to-power convention documented in the
[link budget](../../doc/project/evidence/model/acoustic/link-budget.md).
The 45 kHz pair uses synthetic powers to expose the attenuation difference.
The direct-path medium omits reflections, multipath, transducer response and
spatially varying noise. The ambient noise model requires the complete radio
listening band to lie in 1–50 kHz. A display-only wideband request is treated
separately. Do not mix the reference powers with unconverted acoustic or
electrical thresholds.

Measured results and reproducibility limits are in the
[analytical results](../../doc/project/evidence/model/acoustic/results.md).
This is not a JANUS waveform or conformance test and does not model a calibrated
packet error rate.
