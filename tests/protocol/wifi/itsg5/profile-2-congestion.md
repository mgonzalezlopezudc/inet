# ITS-G5 profile 2 congestion measurement and repetition airtime

> **Kind:** reference · **Status:** snapshot 2026-12-06 · **Seal:** none · **Owns:** — · **Stands on:** [ITS-G5 C8](../../../../plan/pending/its-g5.md#c8--itsg5-measure-ngv-channel-use-and-account-for-repetitions)

IEEE Std 802.11-2024 §§6.5.27 and 31.6 count the time for which the local radio is transmitting or its clear-channel assessment reports busy. The fixed 100 ms window reports whole percent, truncating fractional percent. The profile 2 measurement sends that percentage to the local DCC policy as a ratio.

```mermaid
sequenceDiagram
    participant M as Measuring radio
    participant N as Competing NGV radio
    participant P as Legacy radio
    Note over M: Count local transmission
    N->>M: Overlapping on-channel arrivals
    P->>M: Legacy signal overlaps report boundary
    Note over M: Report the union clipped to each window
```

[ItsG5Profile2Congestion.test](ItsG5Profile2Congestion.test) also fills 26,824 µs of the 30,000 µs rolling budget. The requested burst contains four 936 µs PPDUs. A single copy fits, but the complete burst is held until the oldest airtime ages out. The following attempt checks Equation 7 against the total 3,744 µs of data airtime, starting the off-time clock from the end of the last copy.

ETSI EN 303 797 V2.1.1 §4.6.2 gives the airtime and off-time constraints. IEEE Std 802.11-2024 §31.2.4 defines the SIFS-spaced copies. The simulation treats the burst as one initiated attempt, applies the 4 ms bound to the sum of its PPDU airtimes, and counts the actual PPDUs in the rolling budget. SIFS contributes only to elapsed time. The C7 parent repeats the frames without this shared admission calculation.
