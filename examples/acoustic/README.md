# Analytical acoustic reception

The three configurations send a single abstract packet through generic radios
over the dimensional acoustic medium. They use stationary positions and
synthetic reference powers, with no modem-specific waveform or empirical packet
error model.

- ReferenceBudget uses matched 1 kHz bands at 12 kHz over 1 km. Its spreading
  factor includes Thorp absorption to produce exactly 60 dB of total loss and
  a 20 dB signal-to-noise ratio under the documented reference convention.
- AmbientNoise replaces flat background noise with the analytical frequency
  spectrum for the configured shipping and wind inputs.
- FrequencySelective applies the medium's ten-interval frequency-resolved
  attenuation to a 4.16 kHz band centered at 45 kHz over 10 km.

Run a configuration from this directory after enabling the analytical acoustic
and generic radio features.

```sh
inet -u Cmdenv -c ReferenceBudget
inet -u Cmdenv -c AmbientNoise
inet -u Cmdenv -c FrequencySelective
```

The reference-power convention, numerical checks and limits are described in
the [acoustic link budget evidence](../../doc/project/evidence/model/acoustic/link-budget.md).
