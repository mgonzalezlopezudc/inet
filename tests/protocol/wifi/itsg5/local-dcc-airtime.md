# Local DCC airtime admission

> **Kind:** reference · **Status:** snapshot 2026-12-05 · **Seal:** none · **Owns:** — · **Stands on:** [ITS-G5 C5](../../../../plan/pending/its-g5.md#c5--itsg5-enforce-local-dcc-limits-on-data-transmissions)

C5, **ItsG5: enforce local DCC limits on data transmissions**.

ETSI EN 303 797 V2.1.1 §4.6.1 describes congestion control of data. Section 4.6.2, Equations 4–7, defines transmit-on duration, duty cycle and off-time in terms of an equipment's on-air transmissions. IEEE Std 802.11-2020 §10.3.2.11 requires the immediate response after SIFS for applicable frames. EN 303 797 does not specify how to arbitrate between these requirements when a required response would breach an airtime or spacing limit.

The simulation sends the required response at SIFS and charges it to the same rolling airtime budget as initiated traffic. If that response pushes airtime above 30 ms in one second, the simulation records the overrun and delays the next initiated attempt until it fits. The off-time used for admission begins at the end of the last data PPDU and ends at the next initiated data exchange's first PPDU. These choices define the simulation's admission policy. The tests compare initiated exchanges against that policy and verify the actual response airtime independently.

The HCF prepares the selected DATA and optional RTS using the outgoing PHY modes. The admission policy examines the projected local transmit intervals. On temporary refusal the HCF retains the frame and releases the TXOP. Its wakeup uses the newest report and the latest actual airtime history. Each resumed attempt competes for a fresh EDCA grant. The radio's completed transmissions supply the recorded airtime.

```mermaid
sequenceDiagram
    participant S as Sender with DCC
    participant R as Peer
    Note over S: 30 ms of local airtime in the rolling window
    Note over S: New protected data is held before RTS
    R->>S: Individual DATA
    S-->>R: ACK at SIFS, adds 64 µs
    Note over S: The oldest transmission ages out of the window
    S->>R: RTS in a new EDCA grant
    R-->>S: CTS
    S->>R: DATA at the selected rate
```

[ItsG5DccAirtime.test](ItsG5DccAirtime.test) passed all seven runs in debug mode with seed 0.

| Run | Stimulus | Observed outcome |
| --- | --- | --- |
| 0 | Queue data at 1 ms. Replace high CBR with unavailable, then with 0.62001. Raise and lower CBR while the next attempt waits. | First send at 100 ms. Later sends at 135 and 180 ms. No send during the asserted holds. The value 0.62001 exercises the 25 ms minimum above the congestion threshold. |
| 1 | Unicast with RTS at 3 Mb/s and DATA at 6 Mb/s. Remove the first ACK only. | The retry is deferred. Its RTS starts at 126.512 ms, 25 ms after the previous DATA ended. The retry receives its ACK. |
| 2 | Submit 1,483 and then 1,482 byte PSDUs at 3 Mb/s. | The first is dropped. The second fits exactly 4 ms and transmits. |
| 3 | Replay the submissions and reports from run 0 with DCC disabled. | Sends at 1, 110 and 140 ms. |
| 4 | Fill the budget with seven 4 ms PPDUs and one 2 ms PPDU. Queue protected data and request an ACK at the transmitting station. | No early RTS. The station sends the 64 µs ACK at SIFS and reports that overrun. The queued RTS starts after the rolling budget has room for the exchange. |
| 5 | Use a 128 µs first PPDU and set the ratio to 0.70. | The next transmission follows the independently calculated 58.386 ms off-time and normal contention. |
| 6 | Use a 4 ms first PPDU and sustain a ratio of 0.90. | The next transmission observes the one-second cap. |

The reports injected by the timing fixture set the initial conditions for controlled admission checks. [ItsG5LocalBusyRatio.test](ItsG5LocalBusyRatio.test) separately observes the computed ratio from actual arrivals. Global reports and repetition-burst admission have separate acceptance cases later in the plan.

The rolling window reaches 30.064 ms at the end of the ACK. The test checks the measured overrun separately from the limit on initiated transmissions. No exemption for this ACK has been established.
