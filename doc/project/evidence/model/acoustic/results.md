# Analytical acoustic comparison results

> **Kind:** evidence · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U2 acoustic PHY plan](../../../../../plan/pending/u2-acoustic-phy.md)

The four configurations in the [showcase](../../../../../showcases/acoustic/README.md)
were run on the same host with the debug INET library, seed set 0 and one
transmission per run. Each row recorded one attempt and one packet at the
sink. Integrated background noise is the medium's listening power outside the
transmission; received power is derived from the logged signal and noise
integration. The mean SNIR is the medium's frequency-domain mean, not
necessarily the ratio of integrated powers when the spectrum varies.

| Configuration | Integrated noise (W) | Received power (W; dBm) | Mean SNIR (linear; dB) | Attempts / delivered | Wall time (s) |
| --- | ---: | ---: | ---: | ---: | ---: |
| FixedNoise | 6.50407e-11 | 1.40887e-7; −38.51 | 2166.14; 33.36 | 1 / 1 | 0.74 |
| AmbientNoise | 1.88656e-11 | 1.40887e-7; −38.51 | 7483.07; 38.74 | 1 / 1 | 5.90 |
| CenterFrequency | 4.16e-21 | 6.092e-22; −182.15 | 0.146443; −8.34 | 1 / 1 | 0.68 |
| FrequencyResolved | 4.16e-21 | 1.25505e-21; −179.01 | 0.301694; −5.20 | 1 / 1 | 0.66 |

This is a deterministic smoke comparison, not a statistical performance
claim. Wall times include process startup, NED loading and verbose logging;
they are single measurements with no uncertainty estimate or speed guarantee.
The debug library SHA-256 was
`1fd7e9ba8ebfebd8e5c48ab7fe8df6f364f257f9a880f964283d725465944ebd`.
Measurements and logs were retained during the run in
`/tmp/inet-acoustic-showcase.zDx2RQ`; reproduce with `inet -u Cmdenv -c`
and the configuration name from the showcase directory. Enable
`--cmdenv-express-mode=false` to inspect individual reception decisions.

The first pair uses the same signal and distance while changing only noise.
The second pair uses the same flat noise and signal while changing the
attenuation approximation. The extreme low receiver threshold is intentional;
delivery here is not a prediction for real equipment. These results do not
establish field accuracy, modem PER, statistical confidence or JANUS
conformance. The independent analytic integration checks and the equivalent
power convention are described in [link budget](link-budget.md).
