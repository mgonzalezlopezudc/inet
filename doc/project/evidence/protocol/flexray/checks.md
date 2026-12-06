# FlexRay protocol checks

> **Kind:** procedure · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [FlexRay features](features.md), [FlexRay standards profile](standards.md)

| Feature | Stimulus and expected observation | Source |
| --- | --- | --- |
| FLEXRAY-F-FRAME | At cycle 8, send the §2.7.5 slot 2 startup null frame and slot 10 data frame. Expect the provisioned header CRC and the stated channel-specific trailer bytes, including for the deliberately wrong slot 10 CRC. | [PCTS10 §2.7.5, pp. 679–681](../../../../../../inet-standards/flexray-protocol-conformance-3.0.1.pdf#page=679) |
| FLEXRAY-F-STATIC | Write before slot start, then replace the payload between slot start and its action point. Expect the first value in the assembled frame and the replacement on its next eligible transmission. A spanning or semantically invalid frame produces no receive payload. | [PS10 Figure 5-16 and §§6.3.4.2, 9.3.2.7](../../../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=136) |
| FLEXRAY-F-DYNAMIC | Compare empty, occupied and disturbed minislots. Observe the next action point separately on each channel. Cross the DTS deadline without reaching DTS and expect the drive to stop, with a pending single-shot value retained if FES was never reached. | [PS10 Figures 5-21 and 5-22, pp. 143–144](../../../../../../inet-standards/flexray-protocol-3.0.1.pdf#page=143) |
| FLEXRAY-F-SYNC | Apply known deviations on both channels and test the bounds, missing samples and pairing across successive even and odd cycles. Suppress clock measurements for an ID when the paired channel reports a content error. | [PCTS10 §§2.4.1.1–2.4.1.2, pp. 410–459](../../../../../../inet-standards/flexray-protocol-conformance-3.0.1.pdf#page=410) |
| FLEXRAY-F-WAKEUP | Compare valid symbol pairs with a single symbol and a pair outside its recognition window. During wakeup, qualify a valid header before the truncated payload. Verify distinct results for listen and send collision. | [PCTS10 §§2.5.1–2.5.4, 2.5.16 and 2.5.23](../../../../../../inet-standards/flexray-protocol-conformance-3.0.1.pdf#page=492) |
| FLEXRAY-F-STARTUP | Compare staggered and simultaneous coldstart, an aborted provisional schedule, and integration with one versus two distinct startup identities. Observe state and startup frames through the consistency checks. | [PCTS10 §§2.6.2.5, 2.6.3.2 and 2.7.4.8](../../../../../../inet-standards/flexray-protocol-conformance-3.0.1.pdf#page=574) |
| FLEXRAY-F-MEDIUM | Contend two ingress streams inside and outside the setup window. Disable a branch and apply the same stimulus. Check egress delay and observe wakeup activity after the star's reaction interval. | [EPL10 §§9.3.5–9.3.6, pp. 87–91](../../../../../../inet-standards/flexray-epl-3.0.1.pdf#page=87) |

The [verification record](verification.md) maps these checks to the executed fixtures and build configurations.
