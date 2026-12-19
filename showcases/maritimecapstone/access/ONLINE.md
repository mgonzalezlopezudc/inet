# Online acoustic access experiment

The source selects one of two acoustic interfaces every time it sends an
observation. A controller counts source submissions and gateway admissions
in 10-second epochs. If the fraction admitted in an epoch is below 0.9, the
next observation uses the second interface. Otherwise it uses the first.
An epoch without a submission keeps the last decision.

```mermaid
flowchart LR
    S["📡 Seabed source"] --> P["Primary acoustic CSMA"]
    S --> B["Secondary acoustic ALOHA"]
    P --> G["🛟 Buoy admission"]
    B --> G
    G --> C["⏱ 10-second outcome counts"]
    C --> S
```

The primary receiver sensitivity is deliberately set to 0 dBm, making that
path unavailable in this geometry. The secondary uses -130 dBm. The
interfaces use independent radio media and frequency bands because the two
MACs have different frame formats. The thresholds and radio settings are
experiment inputs. The result is a controlled test of the decision path.

The controller reads simulation signals directly from both endpoints. It
models instantaneous feedback without an over-the-air feedback packet. It
counts arrivals in the epoch in which they occur, so traffic crossing an
epoch boundary can give a misleading ratio. Every successful secondary
epoch makes the next decision return to the unavailable primary. That
oscillation illustrates why this simple policy needs a hold-down interval
or a periodic probe before being used as a control strategy.

With the INET release and debug libraries built and both environments
loaded, run from this directory.

```sh
python3 check_online.py /tmp/online-release
python3 check_online.py /tmp/online-debug --mode debug
```

The checker uses eight offered records and compares the adaptive path with
fixed primary and secondary controls. The controller's `modeChanges` scalar
records transitions. A gateway admission is a local receipt and does not
establish delivery to the final shore application.

| Policy | Buoy admissions | Mode changes |
|---|---:|---:|
| Online | 4 / 8 | 4 |
| Fixed primary | 0 / 8 | Not used |
| Fixed secondary | 8 / 8 | Not used |
| Online, three successful secondary epochs before retry | 6 / 8 | 2 |
| Online, moving buoy and one successful secondary epoch before retry | 6 / 8 | 3 |

The five cases passed in both release and debug builds with seed 0. The
fixed controls override the decision while the controller still observes
signals, so its transition counter is irrelevant in those cases.

The hold-down policy waits for three epochs with successful secondary
traffic before trying the primary again. In the moving-buoy case, the
buoy starts 64 m from the source and travels toward and past it at
0.8 m/s. The primary threshold is -46 dBm. The controller switches to
secondary after one of the first two primary packets is lost. After
probing again, both primary packets in the following epoch arrive. The
path then weakens as the buoy moves away and the controller returns to
secondary. The motion and threshold are synthetic sensitivity choices.
