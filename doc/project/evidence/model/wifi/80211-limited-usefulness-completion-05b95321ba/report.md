# Model-specific Wi-Fi black-box audit update

The comparison is pinned to `05b95321ba9f5b069981430fd3f85cce88f1c84f` on `fix/ieee80211-black-box-test-audit`. It follows the same **313 model-specific assertion groups** rated limited at `747fb8c98f`. It combines the 270 previously limited groups in the matched model audit with 43 groups that were still awaiting an updated assessment at `2f24dc2da7`. Of the 313 groups, 267 retain their ratings from that follow-up audit. The [historical assessments](historical-assessments.tsv) are the corresponding rows from the follow-up audit ledger. The [updated comparison ledger](comparison.tsv) identifies the evidence used for every group.

The targeted re-audit at `2f80273e17a5050535474a315d377ca11301fd79` revisits four unresolved model-specific groups. Three can now be rated correct, and two of those are useful. The re-audit adds evidence for existing assertions. The tested fixtures and model code stayed at the published revision.

## What changed

| Usefulness or disposition | Initial audit | Follow-up audit | Updated comparison | Targeted re-audit |
| --- | ---: | ---: | ---: | ---: |
| Useful | 0 | 198 | 212 | 214 |
| Limited | 313 | 69 | 82 | 80 |
| Tracking only | 0 | 3 | 5 | 5 |
| Historical diagnostic | 0 | 0 | 14 | 14 |
| Awaiting review | 0 | 43 | 0 | 0 |

![Usefulness comparison for the 313 previously limited assertion groups](comparison.svg)

Useful groups increased by **14** since the follow-up audit. Twelve came from completing pending reviews, six Wi-Fi protocol and six module or unit. Two came from strengthened tests, the HT aggregate probe and the Basic post-BAR reservation check. Limited groups increased by **13** during the same interval. Fifteen pending reviews were rated limited, and two previously limited groups moved to useful. [Wi-Fi protocol assessments](wifi-protocol-review.tsv) · [HT aggregate repair](https://github.com/mgonzalezlopezudc/inet/commit/6743b925fb31b5f0e9101c5f49249262fe73c938) · [Basic post-BAR repair](https://github.com/mgonzalezlopezudc/inet/commit/05b95321ba9f5b069981430fd3f85cce88f1c84f)

| Model correctness | Initial audit | Follow-up audit | Updated comparison | Targeted re-audit |
| --- | ---: | ---: | ---: | ---: |
| Correct | 104 | 260 | 290 | 293 |
| Incorrect | 202 | 2 | 0 | 0 |
| Unresolved | 7 | 48 | 18 | 15 |
| Not applicable | 0 | 3 | 5 | 5 |

![Correctness comparison for the 313 previously limited assertion groups](correctness-comparison.svg)

Of the **30** additional correct groups in the updated comparison, 27 came from completing pending reviews and three came from revisiting previously rated groups. The HT aggregate and Basic post-BAR fixture repairs strengthen what their assertions can detect. The revised dropped-frame description corrects the claim to match the existing observations. Its separate paired fixture checks interference. After the targeted re-audit, the remaining unresolved groups are the STA cache-retention assertion and the 14 optional ns-3 equality checks. [Comparison ledger](comparison.tsv)

## Targeted re-audit at 2f80273e17

| Assertion | Correctness | Usefulness | Evidence |
| --- | --- | --- | --- |
| HT management elements, group 7 | Correct | Useful | The decoder exposes the expected incorrect or incomplete state and element presence. The typed pop must reject the chunk for that state. |
| HT management elements, group 8 | Correct | Useful | Serialization must reject the named element with the forbidden-subtype diagnostic. |
| DSSS FCS serialization, group 7 | Correct | Limited | The serializer emits the supplied `0xABCD` as `CD AB`. This check observes byte order. A CRC computation check would need the production computation and an independent expected value. |
| STA lifecycle, group 5 | Unresolved | Limited | Crash, restart and a fresh scan preserve the seeded SSID and BSSID in the MIB. The active association, AP record and timer are cleared. The reviewed implementation and lifecycle evidence establish cache retention in this run. They leave the requirement to retain the cache open. |

Both unit fixtures and the lifecycle module fixture passed in debug mode. In scratch copies, an unrelated `cRuntimeError` replaced the first malformed-input pop and, in a separate run, serialization of the forbidden HT Operation in an association request. The historical `2f24dc2da7` fixture accepted both injected exceptions. The current fixture rejected both at its `rejected` assertion. Both revisions' fixture code ran with the same current INET library. [Four assertion decisions](follow-up-review.tsv) · [Unit results](follow-up-unit-results.json) · [Module results](follow-up-module-results.json) · [Matched HT controls](follow-up-ht-control.txt)

The earlier Block Ack format finding is resolved on this revision. Stock HT and VHT protocol fixtures passed in both profiles. The current shared checker requires a legacy OFDM mode. Replaying the historical VHT MCS 0 substitution produced a received Block Ack in both VHT runs and failed at the STA's response assertion in both. The historical checker had accepted the same substitution. This is separate from the 313-group model-specific comparison. [Current checker](../../../../../../tests/protocol/wifi/WifiCompressedBlockAckTest.h#L21) · [Stock results](follow-up-block-ack-results.json) · [VHT control](follow-up-block-ack-control.txt)

## Module and unit checks

The eight debug module fixtures and three debug unit fixtures passed. They cover 12 historical assertion groups. Six groups protect a specific behavior at the observation boundary and are rated useful. Six are limited to diagnostics, summaries, aggregate outcomes or a narrow internal observation. The ratings combine source review with stock execution. [Review of all 12 groups](module-unit-review.tsv) · [Module results](module-results.json) · [Unit results](unit-results.json)

| Priority assertion | Observed result and coverage |
| --- | --- |
| Block Ack completion cost | Both runs delivered the same 12 datagrams and 8,400 bytes with zero drops. Continuous traffic produced one ADDBA request, one matching response and one DELBA. The three-burst run produced three of each. The check protects these counts under the fixture's workload. DELBA is counted by frame type. |
| Block Ack response wait | The DATA transmit override rejects a call during synchronous Action dispatch. The fixture also requires the same deferred DATA tree to transmit afterward. |
| Response mode selection | Both prediction and the recipient response must select the expected mode and match a separately calculated duration. The duration check can detect a shared airtime error even when the two selected mode pointers agree. |

[Completion-cost run](block-ack-completion-stock.log) · [Response-wait fixture](../../../../../../tests/module/Ieee80211BlockAckResponseWait_1.test) · [Response mode fixture](../../../../../../tests/unit/Ieee80211ResponseModeSelection_1.test)

## Historical ns-3 trace comparison

Keep all 14 standalone workloads as independent INET regressions. All 14 passed with `INET_NS3_REFERENCE` unset. The checker verifies per-flow transmissions and the relevant reception, ACK or retry observations from the INET captures. Each run explicitly skipped the external comparator. [Standalone results](ns3-standalone.log) · [Skip messages](ns3-reference-skips.log)

Treat all 14 exact comparisons as one historical diagnostic contract. They use the same checker for a specially patched ns-3.24.1 executable. Exact equality covers node, access category, application sequence, TX start time and airtime, all in capture order except for the historically sorted two-client ACK cases. The compatibility target was the removed `Ieee80211CompatibleMac`, and the patch changes backoff and ACK timing. The reference executable was unavailable for this run, so equivalence remains unresolved. [Historical setup](../../../../../../tests/misc/ns3/README) · [Comparator](../../../../../../tests/misc/ns3/lib/check_exchange.py)

A controlled replay of one INET capture passed the comparator with identical lines and failed when the first TX start was shifted by 1 ps. This verifies the checker's sensitivity to timing. The replay used recorded INET output as the comparator input. [Replay result](ns3-comparator-control.log) · [Trace difference](ns3-comparator-control.diff)

The [plot script](compare.py) rebuilds both figures and the assertion ledger from the assessment tables in this directory. Run it with Python and Matplotlib.
