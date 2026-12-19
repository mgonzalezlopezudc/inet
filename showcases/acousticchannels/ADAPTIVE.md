# Trading acoustic delivery for energy

**The adaptive modem decoded five of six packets while using 43.75% less
radiated energy than fixed robust mode.** The robust setting decoded all
six. The choice depends on whether the first observation during a noise
increase can be lost. These are deterministic synthetic cases on one
100 m link, with no retransmissions.

The [transmitted feedback comparison](FEEDBACK.md) adds an actual
reverse acoustic channel, report loss and delay, and total radiated
energy accounting.

The [parity experiment](CODING.md) tests how much extra airtime it
takes to recover from short bursts on the same link.

![Six departures in each policy and cumulative radiated energy](doc/adaptive.png)

*Figure 1. Each row uses the same departures and noise schedule.* In A,
crosses mark failed decoding. In B, each point includes the nominal
energy of the entire packet starting at that departure. The shaded
interval raises ambient power by a factor of ten from 4 s through 8 s,
excluding the end.

| Policy | Decoded | Correct payload bits | Total airtime | Radiated energy |
|---|---:|---:|---:|---:|
| Fixed robust | 6/6 | 1224 | 1.80 s | 180 nJ |
| Adaptive | 5/6 | 1020 | 1.35 s | 101.25 nJ |
| Fixed fast | 4/6 | 816 | 0.90 s | 22.5 nJ |

## How the modem chooses

The [transmitter](../../src/inet/physicallayer/wireless/acousticthreshold/AcousticAdaptiveTransmitter.ned)
starts in robust mode. The receiver reports the minimum signal-to-noise-
and-interference ratio (SNIR) and the packet error flag at reception
completion. This is an ideal local simulation signal. No return packet,
delay or reverse transmission energy is modeled. Only the latest
transmission can supply the next decision.

```mermaid
flowchart TD
    A["📡 Next departure"] --> B{"Latest reception successful<br/>and feedback still fresh?"}
    B -->|No| R["Robust<br/>1 kbps · 100 nW"]
    B -->|Yes| P["Project SNIR at 25 nW<br/>using the previous transmit power"]
    P --> C{"Above fast threshold<br/>plus margin?"}
    C -->|No| R
    C -->|Yes| F["Fast<br/>2 kbps · 25 nW"]
    R --> D["🎧 Receiver checks<br/>minimum SNIR"]
    F --> D
    D -.->|"Ideal report at completion"| A
```

*Figure 2. Adaptive policy.* The [receiver](../../src/inet/physicallayer/wireless/acousticthreshold/AcousticRateReceiver.ned)
assumes fixed bandwidth and a constant energy-per-bit requirement.
Its threshold in linear units is the reference threshold multiplied
by the ratio of actual to reference bitrate. Doubling the rate raises
the required SNIR from 3 dB to approximately 6.01 dB. The comparison
is strict. A configured margin affects mode selection only.

For example, the first packet measured a linear SNIR of 37.29.
Reducing power from 100 to 25 nW predicts 9.32, above the fast
threshold of 3.99. The rise in noise takes the actual fast SNIR down
to 0.93 at 5 s. The receiver flags a bit error. At 7 s the transmitter
falls back to robust mode and measures 3.73. That passes the robust
threshold of 2.00 but projects to only 0.93 at fast power. The modem
therefore stays robust at 9 s. The clear-channel report then allows a
return to fast mode at 11 s.

## Controls and boundaries

Each [configuration](adaptive.ini) sends six 204-bit payloads with
96-bit headers. At 1 kbps this occupies 300 ms, at 2 kbps 150 ms.
The main comparison ends at 12 s to avoid starting a seventh packet
at 13 s. The simulation uses explicit synthetic powers and rates.
Radiated energy is power times scheduled frame duration. It excludes
modem electronics, idle consumption and any cost of obtaining feedback.
The [receiver scheduling study](LISTENING.md) accounts for receiver
states separately.

| Additional case | Observed behavior |
|---|---|
| ModemClear | The first robust success enables five fast transmissions. |
| ModemNoisy | All six robust transmissions succeed under sustained noise. |
| ModemRate | Holding power at 100 nW and doubling bitrate in that same noise causes six decode failures. |
| ModemMargin | A 5 dB margin keeps all six clear-channel transmissions robust. |
| ModemExpired | A sample exactly 1.633333333 s old expires at the next departure. |
| ModemTick | One extra nanosecond admits the robust sample. Fast frames finish earlier, so their reports expire and modes alternate. |
| ModemMissing | No reception reaches sensitivity. The transmitter remains robust. |
| ModemGap | The receiver sleeps through the second frame. The third uses robust mode despite the earlier success. |
| ModemOverlap | The next packet has already departed when each of the first two reports arrives. Both reports are ignored for adaptation. |

The generic radio passes corrupted packets to the passive sink with an
error flag. Counting sink packets alone would incorrectly give all
three main policies six successes. The [checker](check_adaptive.py)
verifies the error-based decode reports separately from packet indications,
actual transmit intervals, relative SNIR, mode changes and energy.

## Reproduce

With the acoustic threshold feature enabled, rebuild INET after adding
the new transmitter. Run from the repository root in an active INET
environment with fresh result directories.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/modem-$mode" --mode "$mode" \
        --pattern 'acousticchannels/adaptive.ini:' --jobs 3 &&
    python3 showcases/acousticchannels/check_adaptive.py "/tmp/modem-$mode"
done
python3 showcases/acousticchannels/plot_adaptive.py /tmp/modem-release
```

All twelve configurations passed in both builds. Six additional release
checks rejected a fast bitrate equal to the robust bitrate, excessive
fast power, zero feedback lifetime, negative margin, zero reference
bitrate and an incompatible feedback receiver.
