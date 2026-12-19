# Which acoustic bursts can one parity block repair?

**One parity block raised successful decodes from two to four out of
six** on a synthetic 100 m link. Two layouts achieved that count at
different costs. Three data blocks required 220.8 nJ over six packets,
compared with 241.2 nJ for two data blocks. The shorter blocks changed
which observations survived.

![Packet three and packet five encounter different block boundaries](doc/coding.png)

*Figure 1. Measured receiver start times and outcomes with calculated
block boundaries.* Each bar begins 66.667 ms after transmission starts.
In A the burst affects only D2 in the first layout and straddles D2 and
D3 in the second. In B it crosses D1 and D2 in the first layout but
stays within D2 in the second.

## Cost and outcome under matched noise

The [comparison](coding.ini) sends six 204-bit observations with 96-bit
headers at 1 kbps and 100 nW. Each noise burst multiplies the background
power by 100. The receiver uses a 3 dB minimum signal-to-noise-and-
interference ratio (SNIR) threshold. These synthetic settings isolate
timing effects. The fixed burst positions do not estimate a field error rate.

| Setting | Frame duration | Decoded packet numbers | Radiated energy per frame |
|---|---:|---|---:|
| Uncoded | 300 ms | 4, 6 | 30 nJ |
| Two data blocks and one parity block | 402 ms | 2, 3, 4, 6 | 40.2 nJ |
| Three data blocks and one parity block | 368 ms | 2, 4, 5, 6 | 36.8 nJ |

The first burst corrupts the header in all three cases. Packet 4
illustrates a limit of comparing counts alone. Its burst arrives after
the uncoded packet ends but overlaps the parity block in each coded layout.
Both coded frames remain decodable because all data blocks survive.

## What the simulation models

Set `*.transmitter.transmitter.parityDataBlocks = 2` with the
[adaptive modem](ADAPTIVE.md). Zero keeps the uncoded default. A positive
setting k must be at least two and at most the number of payload bits.
The transmitter divides the payload into k equal blocks, rounds each
block up to a whole bit and charges airtime for k + 1 blocks. For
example, a 205-bit payload uses three 103-bit blocks with k = 2.
The original packet length remains 205 bits at the receiver.

```mermaid
flowchart LR
    A["📡 Preamble and header"] --> B{"Both above threshold?"}
    B -->|No| L["Lost"]
    B -->|Yes| C["Measure minimum SNIR<br/>in each coded block"]
    C --> D{"How many erasures?"}
    D -->|Zero| E["✓ Payload intact"]
    D -->|One| F["✓ Recover from remaining blocks"]
    D -->|Two or more| L
```

*Figure 2. Packet-level erasure model.* Each block at or below threshold
is treated as a known erasure. The receiver models the recovery decision
without serializing parity bits or reconstructing a corrupted bitstream.
A receiver using separate signal parts can abandon a damaged header
before issuing a packet indication. The [BPv7 coding example](../dtncollection/ERASURE.md)
operates on independent bundles and reconstructs actual payload bytes.

The adaptive policy still uses the minimum SNIR over the entire frame.
In CodeSwitch it recovered fast packets 2 and 4 despite weak data
blocks, then conservatively selected robust mode for packets 3 and 5.
All six decoded. This experiment uses a different noise schedule from
the table above.

## Verification

All 12 coding cases and all 12 [modem controls](ADAPTIVE.md) passed
in both release and debug builds. The 48 simulations produced matching
mode choices, decode outcomes and radiated energies across builds.
Both builds used focused recompilation and relinking with existing INET
objects. The acoustic package passed the architecture checks.

The [checker](check_coding.py) compares actual mode selections, transmit
intervals, decode times, payload lengths and radiated energy. CodeBoundary
ends a burst at the first block boundary, 1.264666667 s. The corresponding
burst on the next packet lasts one nanosecond longer. The first packet
survives and the next loses two blocks. Additional cases exercise padding,
a damaged preamble, sustained noise, fixed fast mode and separate
header and data decisions.

CodePlainParts checks that an uncoded receiver evaluates the header
only over its own interval. Previously, a later data burst could cause
early rejection. Packets 2 and 3 now finish reception with a data error,
while the damaged header on packet 1 still stops reception early.
Three invalid settings were rejected in release mode, including negative
and single-block counts and 205 data blocks for a 204-bit payload.

From the repository root with INET active, use fresh result directories.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/coding-$mode" --mode "$mode" \
        --pattern 'acousticchannels/coding.ini:' --jobs 3 &&
    python3 showcases/acousticchannels/check_coding.py "/tmp/coding-$mode"
done
python3 showcases/acousticchannels/plot_coding.py /tmp/coding-release
```
