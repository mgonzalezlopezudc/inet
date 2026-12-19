# What does transmitting modem feedback cost?

On the synthetic 100 m link, the adaptive modem with a clear reverse
channel made the same mode selections as the ideal feedback control.
It decoded **five of six** forward observations. Sending six actual
feedback packets added 1,584 nJ at 1 µW reverse power, bringing
total radiated energy to 1,685.25 nJ. With a 25 nW reverse transmitter
the same six reports used only 39.6 nJ, bringing the total to 140.85 nJ.

![Mode sequences and radiated energy including feedback packets](doc/feedback.png)

*Figure 1. A compares the actual forward selections under distinct
forward and return conditions. B adds forward and reverse radiated
energy on the original forward-noise trace. Fixed robust mode
decoded all six offers and adaptive mode decoded five.*

## Transmitted reception report

The original [adaptive modem](ADAPTIVE.md) receives a notification
directly from the peer radio. The packet-feedback option instead
connects the [feedback source](../../src/inet/physicallayer/wireless/acousticthreshold/AcousticFeedbackSource.ned)
to a dedicated reverse transmitter and listens for reports at the
local reverse receiver.

```mermaid
sequenceDiagram
    participant S as 📡 Data transmitter
    participant R as Data receiver
    participant F as Return transmitter
    participant M as Return receiver
    S->>R: Robust frame at 1 s
    Note over R: 1.366667 s · measure SNIR
    R->>F: Generate 21-byte report
    F->>M: 264 ms report + propagation
    Note over M: 1.697333 s · validate report
    Note over S: 3 s · choose fast if fresh and feasible
    S->>R: Next frame
```

The private 21-byte payload carries a 32-bit simulation transmission
ID, a 64-bit measurement time in simulation ticks, a 64-bit linear
SNIR value, and one decoded flag. It uses actual payload bytes.
The 96-bit generic PHY header gives 264 transmitted bits per report.
The return channel propagates over 100 m at 1,500 m/s and uses
1 kbps by default. Its 25 kHz carrier and separate medium isolate
the forward and reverse noise schedules.

The source rejects corrupted reports and reports from any other
return radio. A report can authorize an upgrade only if its attempt
identity matches the latest forward transmission and its measurement
age is below the configured lifetime. Age starts at the receiver's
measurement, so propagation and airtime consume some of that lifetime.
The return transmitter drops a report if its radio is already busy.
There is no retry or queue on the feedback channel.

| Case | Forward modes | Decoded | Accepted reports |
|---|---|---:|---:|
| ReturnAdaptive, forward noise | RFFRRF | 5/6 | 6 |
| ReturnClear | RFFFFF | 6/6 | 6 |
| ReturnEfficient, 25 nW return | RFFRRF | 5/6 | 6 |
| ReturnSilent | RRRRRR | 6/6 | 0 |
| ReturnCorrupt | RRRRRR | 6/6 | 0 |
| ReturnExpired | RRRRRR | 6/6 | 0 |
| ReturnLate, 100 bps | RRRRRR | 6/6 | 0 |
| ReturnPulse | RFRFFF | 6/6 | 5 |
| ReturnDeadline | RRRRRR | 6/6 | 6 |
| ReturnTick | RFRFRF | 6/6 | 6 |

R and F denote robust and fast data rates and powers. In the slow
return experiment the three transmitted reports arrive after newer
forward attempts, while three others are dropped by the busy return
radio. A ten-second lifetime deliberately keeps the late reports
fresh in age, so their identities alone cause rejection. At the
measurement-age boundary and one tick beyond it, the two timing
controls match the ideal policy. A return noise pulse prevents
the second report from being decoded, so the third forward
observation uses robust mode before valid feedback restores fast.

## Energy accounting

The 1 µW transmitter sends reports for a total of 1.584 s, costing
1,584 nJ in radiated energy. The 25 nW alternative has the same
airtime and costs 39.6 nJ. At this modeled reverse power the
combined 140.85 nJ is 21.75% below the fixed robust forward-only
control, with one fewer decoded observation.

These are synthetic choices, and the sum accounts for radiated
energy only. The radio circuits, receiver energy, clock synchronization,
same-channel contention and framing beyond the generic PHY header
remain outside this comparison. The report generator uses the
simulation's attempt identity and measurement even for a corrupted
forward payload. A real modem would need a decodable protected
identity field and a defined clock or age representation.

## Verification

All ten configurations passed in both builds. The checker verifies
actual return transmission intervals, the 168-bit received report
payload, busy drops, report ages and acceptance, forward mode choices,
decode outcomes and radiated energy. The 12 ideal-feedback modem
controls and 12 coding controls passed in both builds. Two invalid
release configurations rejected a missing or identical reverse radio.

From the activated repository root, use fresh output directories.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/feedback-$mode" --mode "$mode" \
        --pattern 'acousticchannels/feedback.ini:' --jobs 3 &&
    python3 showcases/acousticchannels/check_feedback.py "/tmp/feedback-$mode" || exit 1
done
python3 showcases/acousticchannels/plot_feedback.py /tmp/feedback-release
```
