# OCB EDCA defaults

> **Kind:** reference · **Status:** snapshot 2026-12-05 · **Seal:** none · **Owns:** — · **Stands on:** [ITS-G5 C2](../../../../plan/pending/its-g5.md#c2--ieee80211-apply-ocb-edca-defaults)

C2, **Ieee80211: apply OCB EDCA defaults**. IEEE Std 802.11-2020 Table 9-156 specifies AIFSN 9, 6, 4 and 2 for BK, BE, VI and VO. BK, BE and VI use the PHY's contention-window bounds. VO uses 3–7 with the 10 MHz PHY's CWmin of 15. Section 10.23.2.9 specifies a zero TXOP limit for each OCB category.

The parent EDCAF defaults produce ordinary EDCA timing. The OCB management role supplies the operating mode used to resolve EDCAF defaults. The TXOP procedure enforces the OCB limit at the grant.

```mermaid
sequenceDiagram
    participant P as Peer
    participant S as Contending sender
    participant R as Receiver
    P->>S: Busy period starts
    Note over S: Queue two MSDUs at 1.2 ms
    P-->>S: Busy period ends at 2.456 ms
    Note over S: Wait 32 µs + (AIFSN + slots) × 13 µs
    S->>R: First MSDU in a zero-limit TXOP
    R--xS: ACK removed at the medium tap
    Note over S: Contend again at the increased CW
```

[OcbEdca.test](OcbEdca.test) runs one category at a time with seed 0. The expected initial draws are 15 slots for BK, BE and VI and 3 for VO. The corresponding first-grant times are 2.800, 2.761, 2.735 and 2.553 ms. The test checks the TID, starting window, each retry's effective window through the cap, and a fresh zero-limit TXOP for the second MSDU. The medium tap removes only the receiver's responses at the sender. The test supplies a nonzero TXOP configuration to check that the OCB limit takes precedence.

All four runs passed in debug mode. [N_TxopFragments.test](../11n/N_TxopFragments.test) and [N_TxopFragmentRetry.test](../11n/N_TxopFragmentRetry.test) passed for ordinary EDCA. The zero-limit result covers independent MSDUs in this OCB exchange. Fragment continuation is covered by the separate control cases.
