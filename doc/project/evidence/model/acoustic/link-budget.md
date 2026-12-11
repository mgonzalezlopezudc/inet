# Acoustic reference link budget

> **Kind:** decision · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U2 acoustic PHY plan](../../../../../plan/pending/u2-acoustic-phy.md)

The reference configuration maps squared pressure to equivalent INET power with `K = 1/(1025 × 1500) W/Pa²` and a reference pressure of 1 µPa. A source level at 1 m maps to W, and a noise spectral level maps to W/Hz. Use the same factor for source, noise, sensitivity and absolute energy detection. The factor represents a 1 m² plane-wave reference proxy. Electrical consumption and actual transducer power require separate models.

The independent reference inputs are 160 dB source level, 60 dB transmission loss, 50 dB spectral noise level and a 1000 Hz matched band. The corresponding equivalent source, received and noise powers are 0.006504065 W, 6.504065 nW and 0.06504065 nW. The received level is 100 dB and the integrated noise level is 80 dB, giving 20 dB SNR. The converter test changes the common factor by ten and observes unchanged SNR.

Stojanovic's 2006 analytical model gives the frequency-domain noise levels in §2.2, equation (6), and the absorption coefficient for frequencies above a few hundred Hz in §2.1, equation (3). The 1–50 kHz grid lies inside the paper's stated 100 Hz–100 kHz range of wave-noise dominance. The plan's wind and shipping combinations are evaluation inputs for the analytical model. [Published paper, p. 2](https://web.mit.edu/millitsa/www/resources/pdfs/wuw37-stojanovic.pdf#page=2)

[AcousticPathLoss.cc](../../../../../src/inet/physicallayer/wireless/acoustic/AcousticPathLoss.cc) applies spreading and Thorp absorption relative to its configured reference distance. [DimensionalMediumAnalogModel.cc](../../../../../src/inet/physicallayer/wireless/common/analogmodel/dimensional/DimensionalMediumAnalogModel.cc) multiplies the propagated signal spectrum by either the gain at carrier frequency or a ten-interval approximation. The latter uses the existing `AverageInterpolator`, which takes the mean of the gains at the two interval edges. The medium sums the dimensional background and interfering signals and applies the listening bandpass.

[BackgroundNoisePowerFunction](../../../../../src/inet/physicallayer/wireless/common/signal/PowerFunctions.h) requests a `BandListening` with a null radio and a 0–10 GHz range for the medium visualizer. The ambient noise profile can use this caller distinction to accept a display request and return zero outside its analytical domain. Real radio requests must lie wholly inside the domain.

The sampled AIS method has different conditioning. [AisReceiver.cc](../../../../../src/inet/physicallayer/wireless/ais/AisReceiver.cc) computes an acquisition probability from the training window and applies a length-dependent loss over the encoded post-training interval. This is a separate scalar AIS profile. U2 needs an independently matched acoustic reception profile for empirical validation. The generic cache and first-outcome question remains the U2-C0R investigation.

## Executed numerical checks

```sh
python3 -m unittest discover -s examples/acoustic/scripts -p test_reference_budget.py -v
python3 examples/acoustic/scripts/validate_analytical_grid.py
```

Four converter tests passed. The 132 noise calculations compare exact bin intersections with composite Simpson quadrature, halving the step until estimates differ by less than 0.001 dB. The highest error is 0.000106244 dB in the 1000–2000 Hz band at shipping activity 1 and zero wind. The largest relative discrepancy between the two adjacent bands and their combined band is 2.22 × 10⁻¹⁶.

For 55 flat-spectrum loss cases, the ten-interval approximation differs by at most 0.069836 dB from the quadrature. This occurs in the 42.92–47.08 kHz band at 10 km. All planned cases meet the 0.1 dB approximation target. These checks reproduce the algorithms in independent Python code. Tests that observe actual receive power and interference still belong to U2-C2.
