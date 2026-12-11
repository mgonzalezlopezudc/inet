# IEEE 802.11 standards-facing test follow-up

This report follows 14 historical assertion groups from the initial follow-up at `ae5daf9d24`. The count rated correct within the observed scope rose from **6 to 9** at `4400938309`, then to **11** with the ADDBA and CTS repair at `a3723af68a`. The overrun backlog check brings it to **12 correct**, with **2 remaining observation gaps**. The backlog results use fixture blob `1105fee9c7e72e16aa8a3591094559512e938ada` on top of `a3723af68a`. [Assertion comparison](comparison.tsv) · [Initial stock results](original-stock-results.json) · [Initial stock verdicts](original-stock-verdicts.txt)

| Fixture | Correct after the backlog check | Insufficient observation |
| --- | --- | --- |
| [N_CompressedBaPreparedRts](../../../../../../tests/protocol/wifi/11n/N_CompressedBaPreparedRts.test) | 1, 2, 5, 6, 8, 9 | |
| [N_TxopFragments](../../../../../../tests/protocol/wifi/11n/N_TxopFragments.test) | 1, 3, 7 | 4, 5 |
| [WifiBlockAckSameApReassociation](../../../../../../tests/protocol/wifi/common/WifiBlockAckSameApReassociation.test) | 1, 2, 6 | |

## Verified repairs

- **Prepared-RTS Block Ack, group 9.** The helper now ties the BAR to the peer and TID, checks the AP's SIFS response by radio transmission start, and matches that Block Ack tree at the STA before using the sequence-relative bit. The parent passed a frame whose TID was changed from 6 to 7. The repaired test rejects that frame and accepts the matching TID 6. All five stock configurations passed in debug and release. [Repair](https://github.com/mgonzalezlopezudc/inet/commit/33bc63dbb8) · [Wrong TID before](wrong-tid-before.txt) · [Wrong TID after](wrong-tid-after.txt) · [Correct TID after](correct-tid-after.txt) · [Debug stock](prepared-rts-debug.json) · [Release stock](prepared-rts-release.json)
- **Same-AP reassociation, group 6.** Both endpoints track the packet trees for old-peer TID 6 DATA in their pending queues. The fixture requires a discard for the tracked frames that remain queued and rejects old tracked DATA transmissions once discard starts. Withholding the drop observations fails the queue assertion even though the four old agreement roles clear. The control alters the fixture observation. [Repair](https://github.com/mgonzalezlopezudc/inet/commit/0b8ffc3684) · [Control](hidden-queue-drop.txt) · [Debug stock](reassociation-debug.json) · [Release stock](reassociation-release.json)
- **Zero-limit TXOP fragment ACKs, group 3.** Each selected DATA tree must reach the AP, and the AP must start the corresponding ACK one SIFS after that reception. The STA must receive that ACK tree before the fixture uses its time or airtime. The control replaces the first received ACK at the STA radio-to-MAC boundary with a new packet tree carrying the same bytes, receiver address, and receive timing. The parent passed. The repaired fixture rejects the replacement at the first fragment's ACK step. All seven configurations pass in both debug and release. [Parent control](replacement-ack-before.txt) · [Repaired control](replacement-ack-after.txt) · [Debug results](txop-debug.json) · [Release results](txop-release.json) · [Debug verdicts](txop-debug-verdicts.txt) · [Release verdicts](txop-release-verdicts.txt)
- **Prepared-RTS ADDBA and CTS, groups 1 and 2.** The fixture matches the ADDBA request and response by peer, TID, and dialog token. It observes the selected RTS at the AP and requires the STA to receive the same CTS tree that the AP started after SIFS. The STA's resulting DATA must start after SIFS from that CTS. The parent selected a wrong-token response and later timed out waiting for an RTS. The repaired fixture rejects it at the ADDBA response. The parent accepted the same-address replacement CTS, and the repaired fixture rejects it at the CTS assertion. [ADDBA and CTS repair](https://github.com/mgonzalezlopezudc/inet/commit/a3723af68a2647306f686e7d6e4bdbc34231f662) · [Parent token control](dialog-before.txt) · [Repaired token control](dialog-after.txt) · [Parent CTS control](cts-before.txt) · [Repaired CTS control](cts-after.txt)
- **Prepared-RTS overrun backlog, group 6.** A second datagram enters the STA pending DATA queue at 1.004 s. The opening DATA ends at 1.004930 s, which is 24 µs after the grant deadline. Exactly one DATA or management frame uses that opening grant. The queued packet then transmits in a fresh grant beginning at 1.005315 s and reaches the AP. Disabling only the second source preserves the opening stimulus and fails the required arrival of a waiting packet. All five configurations passed in debug and release. [Backlog present](overrun-backlog-present.txt) · [No backlog](overrun-no-backlog.txt) · [Debug results](overrun-debug.json) · [Release results](overrun-release.json) · [Debug verdicts](overrun-debug-verdicts.txt) · [Release verdicts](overrun-release-verdicts.txt)

## Remaining observation gaps

- The fragment fixture now uses the matching ACKs. The multiple-protection opening check still does not establish the entire estimate or the governing reservation in RTS-protected cases (group 4). The final Duration/ID lower bound checks response coverage but leaves over-reservation possible, including in the fallback case (group 5).

## Standards basis

The requirements below refer to IEEE Std 802.11-2024. The page numbers are physical PDF pages in the shared INET standards corpus.

| Contract | Normative clause |
| --- | --- |
| Immediate ACK response, fragment exchange, and zero-limit TXOP | §10.3.2.3.3, pp. 1889–1890, §10.4, pp. 1935–1936, and §10.23.2.9, pp. 2012–2014 |
| Single and multiple protection Duration/ID | §9.2.5.2, pp. 710–712 |
| ADDBA setup, Compressed BAR and BA, and solicited response | §10.25.2, pp. 2051–2056, §9.3.1.7.2, p. 720, §9.3.1.8.2, p. 723, and §10.25.6.5, pp. 2062–2064 |
| Current AP in the Reassociation Request and ordinary Block Ack and queued-data reset on successful same-AP reassociation | §9.3.3.7, p. 795, §11.3.5.4(c), pp. 2531–2533, and §11.3.5.5(q), pp. 2533–2536 |

The stock runs use the configured propagation, protection and RTS cases. The controls use scratch fixture copies and the same debug INET library. This report covers only the 14 listed groups. The [model-specific follow-up](../80211-limited-usefulness-completion-05b95321ba/report.md) retains its own assertion inventory.
