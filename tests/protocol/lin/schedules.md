# LIN schedule and network management checks

[LinSchedules.test](LinSchedules.test) verifies that two simultaneous door updates survive a collision and that a change to the parking schedule leaves the current lamp transfer intact. The fixture has one master, three publishers and a passive monitor. It runs for up to 100 ms at 19,200 bit/s with seed set 0.

## Frame evidence

The [LIN 2.2A Protocol Specification §§2.3.1–2.3.3](https://community.nxp.com/pwmxy87654/attachments/pwmxy87654/16-bit/18786/3/LIN_Specification_Package_2.2A.pdf#page=31) defines parity, checksum and timing. For each monitored packet the test adds the nominal 34-bit header duration, the configured 100 µs response space and ten bit periods per data or checksum byte to the slot start. The simulation rounds the header and response durations separately. The test uses fixed expected bytes, independent of the model's parity and checksum functions.

| Slot starts (ms) | Monitor bytes in hexadecimal | What this distinguishes |
|---|---|---|
| 0 | None | Both updated publishers reply to protected ID (PID) 20. The master reports a collision and suppresses delivery. |
| 6, 11 | `55 92 92 10 CA`, `55 A3 A3 20 98` | Each unconditional poll retains its own PID in the first data byte. The two slots take 5 and 7 ms. |
| 18, 38 | `55 C1 11 2D`, `55 42 22 9B` | The higher-priority update, available at 3 ms, precedes the lower-priority update, available since 1 ms. The latter remains pending. |
| 24, 44, 64 | `55 47 01 FE` | The classic checksum excludes the PID. The last response finishes at 66.9125 ms despite the request to park at 65 ms. |
| 32, 52 | None, then `55 20 92 33 1A` | Successful polls clear both updates. The new left-door sample at 51 ms causes a single reply with the event PID in the header. |
| 58 | None | With both master updates delivered, the sporadic slot has no header. |
| 72 | `55 3C 00 FF FF FF FF FF FF FF 00` | The go-to-sleep request uses the classic checksum. |

## Wake-up evidence

```mermaid
sequenceDiagram
    participant App as Schedule selector
    participant B as LIN master
    participant R as Right door
    App->>B: 65 ms · Select park
    B->>R: 72 ms · Start go-to-sleep request
    Note over B,R: 78.558333 ms · Request complete, bus asleep
    App->>B: 85 ms · Select normal
    R->>B: 90 to 90.25 ms · Wake pulse
    Note over B,R: 2 ms readiness delay
    B->>R: 92.25 ms · First normal header
```

The test guards against a header during sleep and requires the next event header at 92.25 ms. The [example checker](../../../examples/automotive/lin/check.py) independently verifies both transitions in the `linSleeping` vector and checks the four-second inactivity case. The [schedule and network management clauses](https://community.nxp.com/pwmxy87654/attachments/pwmxy87654/16-bit/18786/3/LIN_Specification_Package_2.2A.pdf#page=39) describe the behavior in §§2.4 and 2.6. This test assumes an ideal, successful wake pulse. It does not evaluate wake retries or electrical collision timing.

## Master polling across tables

[LinMasterPolling.test](LinMasterPolling.test) checks the master as the sole publisher of every sporadic member. [LIN 2.2A §2.3.3.3, page 37](https://community.nxp.com/pwmxy87654/attachments/pwmxy87654/16-bit/18786/3/LIN_Specification_Package_2.2A.pdf#page=37) allows direct polls in a different table. A successful transfer clears the pending update and leaves the current payload available for further polls.

| Start (ms) | Active table | Sample available for ID 8 | Expected monitor result |
|---:|---|---|---|
| 0 | Sporadic | 1 at 0 ms | `55 08 01 F6` |
| 5 | Direct poll | Unchanged | `55 08 01 F6` repeats |
| 10 | Direct poll | 2 at 8 ms | `55 08 02 F5` |
| 15 | Sporadic | Already delivered | No header |
| 20 | Sporadic | 3 at 19 ms | `55 08 03 F4` |
| 25 | Direct poll of ID 9 | No ID 9 sample | `55 49 00 B6` uses the model's zero initial value |

A 26 ms reproduction with ID 8 alone and no ID 9 poll originally produced two missing responses and delayed the second sample until 15 ms. The same run after the fix delivered all four transfers with no missing responses. The 15 ms slot remained silent.

## Reproduction

Run from the checkout root with a debug library and `Lin` enabled. The [unconditional test](unconditional.md) covers the original array configuration in three runs. The two schedule tests have one run each.

```sh
opp_run_protocol_tests --load ./inet.opp -p inet -m debug -w '^tests/protocol/lin$' -f 'Lin(Unconditional|Schedules|MasterPolling)\.test$'
python3 examples/automotive/lin/check.py --debug
```
