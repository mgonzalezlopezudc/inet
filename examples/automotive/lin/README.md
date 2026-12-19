# Scheduled LIN body electronics

A door controller publishes two bytes in even slots and a mirror controller publishes four bytes in odd slots. A third node receives every valid frame. Run from this directory after enabling the `Lin` feature and building INET in debug mode.

```sh
inet --debug -u Cmdenv -c Nominal -r 0
inet --debug -u Cmdenv -c Missing -r 0
inet --debug -u Cmdenv -c Corrupt -r 0
inet --debug -u Cmdenv -c Scheduled -r 0
inet --debug -u Cmdenv -c Inactive -r 0
python3 check.py --debug
```

The 41 ms run starts five 10 ms slots. Only four finish before the time limit. In `Nominal` the monitor receives all four frames. In `Missing` the door stays silent, so the master counts two missing responses when the following slots start. In `Corrupt` the mirror flips one checksum bit in each response, so the master reports two invalid responses. Both faults leave the unaffected publisher's two frames intact.

![Qtenv shows the LIN master connected to the door controller, mirror controller and monitor in Nominal.](topology.png)

## Figure 1. First two nominal slots

The bus broadcasts each header and completed frame to all three nodes. For clarity the diagram shows the responding node for each header and the passive monitor for each completed frame. The bus schedules response completion after the publisher provides its bytes.

```mermaid
sequenceDiagram
    participant B as LIN master and bus
    participant D as Door ECU
    participant M as Mirror ECU
    participant R as Passive monitor
    Note over B,R: First slot starts at 0 ms
    B->>D: Header ends at 1.771 ms, protected ID 0x92
    D->>B: Two data bytes and checksum 0x67
    B->>R: Valid door frame at 3.333 ms
    Note over B,R: Second slot starts at 10 ms
    B->>M: Header ends at 11.771 ms, protected ID 0xA3
    M->>B: Four data bytes and checksum 0x43
    B->>R: Valid mirror frame at 14.375 ms
    Note over B,R: Door slot repeats at 20 ms
```

## Figure 2. Collision recovery and schedule switching

In `Scheduled`, both doors have new data at the first event-triggered header. The master detects two simultaneous responses. It polls each door in its own slot, then continues with the sporadic slot it would otherwise have reached at 6 ms. Collision resolution therefore costs 12 ms in this example.

```mermaid
sequenceDiagram
    participant B as Master
    participant D as Doors
    participant L as Lamp
    participant M as Monitor
    B->>D: 0 ms · Event header
    D--xB: Both doors reply
    B->>D: 6 and 11 ms · Individual polls
    B->>M: Both door updates delivered separately
    B->>M: 18 ms · Master update 1
    B->>L: 24 ms · Poll lamp
    B->>D: 32 ms · No pending door updates
    B->>M: 38 ms · Deferred master update 2
    B->>L: 44 ms · Poll lamp
    B->>D: 52 ms · Event header
    D->>B: Only the left door replies
    Note over B,M: 58 ms · No master update, slot stays empty
    B->>L: 64 ms · Poll lamp
    Note over B,L: 65 ms · Request to park during the lamp transfer
    B->>M: 66.9125 ms · Valid lamp frame
    B->>M: 72 ms · Go-to-sleep slot starts
    D->>B: 90 ms · Right door starts wake pulse
    B->>D: 92.25 ms · Next event header
```

The [schedule file](body.xml) and [scenario script](omnetpp.ini) separate repeatable bus timing from application choices.

* Each `frame` declares a six-bit signal frame identifier (0–59), data length (1–8 bytes) and optional `checksum="classic"`. The default enhanced checksum includes the protected identifier (PID), which combines the ID and two parity bits. Configure `classicChecksum` on the corresponding node when using the classic model.
* A named `schedule` repeats, starting with the first table unless `activeSchedule` names another. Changing that parameter requests a switch at the next slot boundary, overriding any pending collision resolution. A request while asleep waits for wake-up. Each `slot`, `event`, `sporadic` or `sleep` specifies its own duration.
* A `slot` polls one unconditional publisher. The node samples ordered `dataUpdates` through header completion. For live updates, change its mutable `data` or send a fixed-length payload packet to `dataIn`. Updates during transmission remain available for the next poll.
* An `event` polls updated publishers with matching `eventId`. Set `initiallyUpdated` for pending data at startup. Associated frames share a length and checksum model, and reserve their first data byte for their own PID even during individual polls. The `resolve` table must poll every member. A collision yields no completed frame, while an unanswered event header is valid silence.
* A `sporadic` slot sends the first pending member in the listed priority order. The latest due `masterUpdates` sample for each ID replaces any older unsent value at slot start. Other IDs stay pending. Without an update the entire slot passes without a header.
* The master owns each sporadic member across all tables. A different table may poll that ID directly. Such a poll sends the latest bytes even if an earlier transfer cleared the pending flag. Before the first sample, direct polls return zero-filled data by model convention. To choose another initial value, set a sample at 0 s. An ID in `masterUpdates` must be a sporadic member. Do not assign a second publisher on a node.
* A `sleep` slot sends the go-to-sleep command (ID 60, classic checksum). Inactivity can also suspend an XML schedule. In `Inactive` the empty sporadic slots generate no traffic for 4 s. A node can issue one wake pulse at `wakeTime`. The bus clears `linSleeping` at the trailing edge and waits `wakeDelay` before restarting. Here the 250 µs pulse and 2 ms readiness delay determine the first new header.

## Timing and limits

The model follows [LIN 2.2A, Protocol Specification §§2.3–2.4](https://community.nxp.com/pwmxy87654/attachments/pwmxy87654/16-bit/18786/3/LIN_Specification_Package_2.2A.pdf#page=31) for parity, checksums, nominal bit counts, frame types and schedules, and [§2.6](https://community.nxp.com/pwmxy87654/attachments/pwmxy87654/16-bit/18786/3/LIN_Specification_Package_2.2A.pdf#page=45) for sleep and wake. The example chooses 19.2 kbit/s, the listed slots, delays and data. A sync byte, PID, data and checksum travel as bytes. The bus accounts for the break, delimiter and start/stop bits in transmission time.

For `n` data bytes, a transfer takes 34 header bits plus 10 × (n + 1) response bits at the configured bitrate, plus `responseDelay` (100 µs in `Scheduled`). XML slots must exceed both this duration and 1.4 times the nominal duration without the delay, assuming zero master jitter. The original `frameIds` and `dataLengths` arrays retain uniform slots and the nominal timing check. For invalid responses the master still models the expected byte count.

Use direct connections and distinct publishers. The bus treats simultaneous replies as collisions at header completion and assumes reliable wake detection. It omits electrical arbitration, drift, byte gaps, wake retries, individual ECU power states and general diagnostic transport. The go-to-sleep command is the only modeled diagnostic request. Use `linFrame` for completed valid frames and `linHeader` for transmission attempts. The model accepts long response delays for stress tests when the transfer still fits its slot. It does not enforce the standard's maximum response duration.

## Phase 2 verification report

First we replayed the uniform schedule with a silent and a corrupt publisher. We then checked the variable slots, recovery order, update priorities, delayed lamp transfer and wake-up. Finally we ran a silent table for 4.1 s and verified the inactivity timeout. The [checker](check.py) reads run 0 scalars and vectors with seed set 0. It also checks four setup errors, covering a 4 ms two-byte slot, incomplete recovery, a direct poll in the same table as its sporadic group and a conflicting event publisher.

| Configuration | Time limit | Headers | Valid frames at monitor | Missing | Invalid | Collisions |
|---|---:|---:|---:|---:|---:|---:|
| Nominal | 41 ms | 5 | 4 | 0 | 0 | 0 |
| Missing | 41 ms | 5 | 2 | 2 | 0 | 0 |
| Corrupt | 41 ms | 5 | 2 | 0 | 2 | 0 |
| Scheduled | 100 ms | 12 | 9 | 0 | 0 | 1 |
| Inactive | 4.1 s | 0 | 0 | 0 | 0 | 0 |

The three uncompleted headers in `Scheduled` are the collision and two quiet event polls. The monitor therefore sees nine valid frames. See the [unconditional](../../../tests/protocol/lin/unconditional.md) and [schedule](../../../tests/protocol/lin/schedules.md) protocol checks for packet bytes and completion times.

Two additional 5.1 s boundary runs checked the timer behavior. A legacy configuration with 5 s slots still delivered two frames. An XML configuration with one 6 s slot and a deliberately exaggerated 5 s response delay delivered one frame. In this abstraction the cluster counts inactivity from the end of the pending transfer. Neither timing choice represents an operating vehicle.
