# IEEE 802.11 Basic Block Ack opening follow-up

The `2f24dc2da7` black-box audit left all 12 standards-facing groups in these three Wi-Fi fixtures unresolved. The targeted audit at `bb7775dacb` found insufficient observation in all 12. The [opening repair](https://github.com/mgonzalezlopezudc/inet/commit/4c83264f678160a294aa1a349c18260aa91a8b69) raised the count to 10. The budget and timing follow-up on top of `b997e38591` brings the count to **12 of 12** within the observed workloads. Seven model-specific groups remain correct, up from four correct and three unresolved in the black-box audit. [Assertion ledger](comparison.tsv).

![Basic Block Ack opening assertion verdicts before and after the repair](comparison.svg)

## What changed

The opening tests now match the successful ADDBA exchange by peer, TID and dialog token. The protected cases follow the selected RTS to the AP and match the station's received CTS to the AP's SIFS transmission. The multiple-protection and RTS-policy fixtures correlate the DATA, BAR and Basic Block Ack before checking the bitmap. The multiple-protection fallback identifies the AP's Normal Ack for the selected DATA. The aggregate fixture verifies the AP's received MSDU prefix against the pending queue at grant start and bounds the protected DATA PPDU using the station radio's transmission interval.

The queue at grant start can still contain priming traffic. The aggregate assertions establish which queued MSDUs were sent when the later workload opened, including their order, addresses and lengths. The model-specific classifications apply to the observed refusal, selected-pair and direct-opening policy choices.

The final two groups verify these contracts.

- **RTS-policy group 3.** In the threshold case, the selected 766-octet PSDU exceeds the live 500-octet threshold. Both protected cases match the selected DATA tree at the radio and require a PPDU start one SIFS after CTS reception. A control adds 1 µs to the 10 µs SIFS in the threshold case without moving DATA to a different grant. The previous assertion passed and the radio assertion rejects it. See IEEE Std 802.11-2012 §9.3.5 for the RTS threshold and CTS-to-DATA timing rule.
- **Aggregate group 4.** The radio measures the direct opening PPDU, and the test checks the entire selected grant from its first transmission to its last PPDU or matching Block Ack reception. The four grants with BAR/Block Ack include the AP's matching response in the budget. The 6 Mb/s protected and 550 µs direct grants release after one DATA PPDU. The first later BAR in the 6 Mb/s trace belongs to another grant. In the 550 µs case, stock DATA takes 374 µs. A 24 Mb/s control preserves the 2132-octet aggregate and increases its actual PPDU to 738 µs, which the previous assertion accepted. See IEEE Std 802.11-2012 §9.19.2.2 for the nonzero TXOP limit. [Six-grant measurements](final-budget.tsv).

The model-specific direct-opening settings and grant choices are INET decisions under the configured workloads. The 300 µs fallback's ACK group verifies identity and SIFS after the selected DATA. A complete exchange budget is outside that group's observation.

## Executed evidence

The focused selection passed **eight fixture files per mode**. The three revised fixtures ran 15 configurations per mode, with counts of 3 for multiple protection, 6 for RTS policy and 6 for aggregate limit. The five other selected files use the shared Block Ack test support. [Stock verdicts](stock-verdicts.txt).

Six frame mutations passed their corresponding parent assertions and failed the revised ones. The changes were replacement CTS and ACK packet trees, wrong-TID Basic Block Ack in two fixtures, a rewritten first A-MSDU subframe destination, and a forced 1 Mb/s DATA PPDU. The last control schedules 17.248 ms of DATA airtime and crosses both the CTS and TXOP deadlines. [Control verdicts](control-verdicts.txt).

The final follow-up reran all 15 configurations in debug and release and rejected both new controls at the intended radio assertions. The same scratch binaries passed with each injection disabled. [Final stock verdicts](final-stock-verdicts.txt), [final control verdicts](final-control-verdicts.txt).
