# IEEE 802.11 Basic Block Ack opening follow-up

The [test repair](https://github.com/mgonzalezlopezudc/inet/commit/4c83264f678160a294aa1a349c18260aa91a8b69) follows the same assertion groups across three Wi-Fi fixtures. The `2f24dc2da7` black-box audit left all 12 standards-facing groups unresolved. The targeted audit at `bb7775dacb` found insufficient observation in all 12. The revised tests provide sufficient evidence for **10 of 12**. The seven model-specific groups are compared against the black-box audit, where four were rated correct and three were unresolved. All seven now verify their stated INET policy or scheduling behavior within the observed workloads. [Assertion ledger](comparison.tsv).

![Basic Block Ack opening assertion verdicts before and after the repair](comparison.svg)

## What changed

The opening tests now match the successful ADDBA exchange by peer, TID and dialog token. The protected cases follow the selected RTS to the AP and match the station's received CTS to the AP's SIFS transmission. The multiple-protection and RTS-policy fixtures correlate the DATA, BAR and Basic Block Ack before checking the bitmap. The multiple-protection fallback identifies the AP's Normal Ack for the selected DATA. The aggregate fixture verifies the AP's received MSDU prefix against the pending queue at grant start and bounds the protected DATA PPDU using the station radio's transmission interval.

The queue at grant start can still contain priming traffic. The aggregate assertions establish which queued MSDUs were sent when the later workload opened, including their order, addresses and lengths. The model-specific classifications apply to the observed refusal, selected-pair and direct-opening policy choices.

Two standards-facing groups still have observation gaps.

- **RTS-policy group 3.** The fixture correlates the CTS and DATA within the modeled grant. It does not independently check that the selected DATA exceeds the applicable RTS threshold or starts one SIFS after the CTS.
- **Aggregate group 4.** The protected DATA PPDU fits both deadlines, and the 1 Mb/s control verifies that this bound is enforced. The direct 550 µs case does not measure the winning exchange, and the protected cases stop at DATA reception. The historical claim covers the complete exchange budget, including any required immediate response.

The model-specific direct-opening settings and grant choices are INET decisions under the configured workloads. The 300 µs fallback's ACK group verifies identity and SIFS after the selected DATA. A complete exchange budget is outside that group's observation.

## Executed evidence

The focused selection passed **eight fixture files per mode**. The three revised fixtures ran 15 configurations per mode, with counts of 3 for multiple protection, 6 for RTS policy and 6 for aggregate limit. The five other selected files use the shared Block Ack test support. [Stock verdicts](stock-verdicts.txt).

Six frame mutations passed their corresponding parent assertions and failed the revised ones. The changes were replacement CTS and ACK packet trees, wrong-TID Basic Block Ack in two fixtures, a rewritten first A-MSDU subframe destination, and a forced 1 Mb/s DATA PPDU. The last control schedules 17.248 ms of DATA airtime and crosses both the CTS and TXOP deadlines. [Control verdicts](control-verdicts.txt).
