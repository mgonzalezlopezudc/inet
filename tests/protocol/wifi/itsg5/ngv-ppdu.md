# Single-stream 10 MHz NGV PPDUs

> **Kind:** reference · **Status:** snapshot 2026-12-06 · **Seal:** none · **Owns:** — · **Stands on:** [ITS-G5 C6](../../../../plan/pending/its-g5.md#c6--ieee80211-model-10-mhz-ngv-ppdus)

IEEE Std 802.11-2024 Tables 32-6 and 32-21 define timing and coded bits per symbol. Equation (21-62) gives the initial symbol count, §19.3.11.7.5 determines whether LDPC needs another symbol, and Equation (32-36) inserts a midamble before the next data symbol after each complete interval. Equation (32-8) encodes the resulting duration in L-SIG. ETSI EN 303 797 V2.1.1 §4.3.1 and Table 6 specify the three mandatory 10 MHz modes and the supported periodicities.

| MCS | Midamble period (symbols) | PSDU lengths (B) | Initial data symbols | LDPC extra symbol | PPDU durations (µs) | L-SIG LENGTH |
| --- | ---: | --- | --- | --- | --- | --- |
| 0 | 4 | 466, 467 | 144, 145 | No | 1512, 1528 | 549, 555 |
| 1 | 8 | 466, 467 | 72, 73 | No | 720, 736 | 252, 258 |
| 3 | 16 | 609, 610 | 47, 48 | Yes | 480, 496 | 162, 168 |

For MCS 3 with 609 bytes, rounding `(8 × 609 + 16) / 104` up gives 47 symbols. The LDPC rate match adds one, and `(48 − 1) / 16` truncated to an integer gives two midambles. The initial fields occupy 80 µs, so this PPDU occupies `80 + 8 × (48 + 2) = 480 µs`. Its L-SIG LENGTH is `3 × ((480 − 40) / 8) − 3 = 162`.

```mermaid
sequenceDiagram
    participant S as NGV sender
    participant R as NGV receiver
    participant L as Legacy peer
    S->>R: L-SIG, RL-SIG, NGV-SIG, RNGV-SIG, training and data
    S-->>L: On-channel energy throughout PPDU
    Note over L: A queued frame defers while the signal is present
    Note over R: Decode one payload
    L->>R: Legacy frame after channel access resumes
```

[NgvPpdu.test](NgvPpdu.test) checks actual on-air width, frequency, duration and typed and serialized SIGNAL fields, along with delivery, legacy deferral and a legacy decode control. The parent lacks the NGV mode set. The model represents the extra symbol and training in airtime and applies packet-level rate-1/2 convolutional error curves as a proxy for LDPC. These checks cover no PHY sensitivity estimates and no channel-estimation gains from midambles.

With zero propagation delay, the receiver must stay busy until the sender finishes the PPDU. The observer checks every transition back to idle, so a later valid transition cannot hide an early one.
