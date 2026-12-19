# Can a pickup coil receive the observation?

**At 3 m the baseline receiver missed all three packets.** The estimated
power was 67.3 pW, below its 100 pW sensitivity. Doubling either the
pickup turns or the carrier frequency raised the ideal power to 269.2 pW
and restored all three packets. This result depends on the assumed
circuit and alignment. It does not establish a range for seawater.

![Calculated and measured power versus distance and two ways of crossing the receiver threshold](doc/induction.png)

*Figure 1. A compares the standalone calculation with simulated receiver
measurements on a logarithmic scale. B holds distance at 3 m.* The
baseline point at 3 m comes from a second run with a 10 pW threshold.
The original receiver had no decoded packets from which to measure power.
The dashed line shows its 100 pW threshold.

## From loop geometry to a received packet

The [packet study](induction.ini) reuses the stationary radio positions
and packet source from the acoustic comparison. It selects a generic
radio medium with [InductionPathLoss](../../src/inet/physicallayer/wireless/induction/InductionPathLoss.cc).
The transmitter sends 204 payload bits and a 96-bit header at 1 kbps at
1, 6 and 11 s. Each frame occupies 300 ms.

```mermaid
flowchart LR
    A["⚡ 1 W drive<br/>10 Ω"] --> B["100 turns<br/>10 cm radius"]
    B -->|"Axial gap d"| C["Pickup coil<br/>2 cm radius"]
    C --> D["Ideal load<br/>50 Ω"]
    D --> E{"Power reaches<br/>sensitivity?"}
    E -->|Yes| F["📥 Radio processes frame"]
    E -->|No| G["No reception"]
```

*Figure 2. Signal path for the baseline settings.* Both loops have
100 turns. The source operates at 10 kHz. The antennas have unity gain
and the receiver sees 1 pW of background power with no other transmitters.

The [standalone calculation](environment/hybrid.py) approximates uniform
magnetic flux across a small coaxial pickup. With source radius $a$,
pickup radius $b$, turn counts $N_t$ and $N_r$, and axial gap $d$,
the mutual inductance is

$$
M = \frac{\mu_0 N_t N_r \pi b^2 a^2}{2(a^2+d^2)^{3/2}}.
$$

The native model infers squared RMS current from drive power divided by
drive resistance. It converts the induced voltage to ideal load power,
giving this power ratio at carrier frequency $f$.

$$
\frac{P_r}{P_t} = \frac{(2\pi f M)^2}{R_{\rm drive} R_{\rm load}}
                   \exp(-\alpha d).
$$

The optional coefficient $\alpha$ applies to **power** and defaults to
zero. At 2 m, changing it from 1 to 1.1 per metre reduced predicted
power from 103.3 to 84.6 pW. The logger went from three packets to zero.
Both coefficients are synthetic sensitivity settings.

The model assumes coaxial loops regardless of node orientation. It
rejects $b > 0.1\sqrt{a^2+d^2}$ and gain above one. The medium uses its
default constant propagation speed of 299,792,458 m/s for event timing.
This experiment omits coil tuning, orientation changes, conductivity
physics and a measured modem error curve. The apparent benefit of
raising frequency assumes unchanged drive and load resistances.

## Verification

The [checker](check_induction.py) uses the independent voltage calculation
to predict which frames reach sensitivity. For each delivered frame it
multiplies the recorded minimum signal-to-noise-and-interference ratio by
the background power and checks the result to relative tolerance $10^{-9}$.
It also checks packet sizes and completion times. Doubling either
resistance halved the power at 2 m to 381.7 pW.

All ten configurations passed in both release and debug builds using
focused recompilation and relinking. Five additional release runs
rejected zero turns, an oversized pickup, zero drive resistance,
negative attenuation and a gain above one.

From the activated repository root, enable the InductionPathLoss and
AcousticChannelImportExamples features and use fresh output directories.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/induction-$mode" --mode "$mode" \
        --pattern 'acousticchannels/induction.ini:' --jobs 3 &&
    python3 showcases/acousticchannels/check_induction.py "/tmp/induction-$mode"
done
python3 showcases/acousticchannels/plot_induction.py /tmp/induction-release
```
