# JANUS edition investigation

> **Kind:** report · **Status:** partial · **Seal:** none · **Owns:** — · **Stands on:** [JANUS source record](../../protocol/janus/standards.md), [U1 plan](../../../../../plan/pending/u1-janus.md)

The permitted ANEP-87 Edition A Version 1 PDF was retrieved and matched the existing SHA-256 `df846a438cb21211ca2fa5beb63cf67ebf38c45920477a46cff9f9d05cd536fb`. Its initial-band, carrier-sensing, cargo and scheduling requirements remain the basis for the 2017-specific investigations. [ANEP-87 Edition A Version 1](https://jedi-sec.us/downloads/MISC_PDF/ANEP-87%20EDA%20V1%20E.pdf)

A current defence standards catalogue identifies ANEP-87 Edition A Version 2 dated 27 February 2024. The NATO Standards Office record and a directly constructed public-document URL were inaccessible during this investigation. The public `janus-uw/standard` repository contains a README but no edition text. There is no verified Version 2 document hash or clause comparison in this record. [Ukrainian Ministry of Defence standards catalogue](https://mod.gov.ua/assets/Katalog_chinnih_standartiv_NATO_b8e0a9ec57.pdf) · [JANUS standard repository](https://github.com/janus-uw/standard)

The standards distributor lists a 108-page English PDF for purchase. The US ASSIST public record identifies the 2017 STANAG cover and requires a sign-in to view the document images. The 2024 clause comparison requires access to the actual edition. [Edition A Version 2 distributor listing](https://www.intertekinform.com/en-gb/standards/nato-anep-87-ed-a-ver-2-2024-737592_saig_nato_nato_3378714/) · [US ASSIST record](https://quicksearch.dla.mil/qsDocDetails.aspx?ident_number=284318)

CMRE reports that the revision added frequency bands and that the revised STANAG was released in 2024. The reports establish the existence of the release and the broad change in band coverage. The exact band edges, timings and compatibility rules still require the normative edition. [CMRE 2023 annual report, p. 31](https://www.cmre.nato.int/wp-content/uploads/2024/06/CMRE-AR-2023.pdf#page=31) · [CMRE 2025 annual report](https://www.cmre.nato.int/ar25/maritime-unmanned-systems-enablers/)

| Comparison | Evidence status |
|---|---|
| Changes, unchanged requirements and new profiles | Version 2 normative text unavailable |
| Initial band, timing, access, cargo and scheduling in Version 2 | Unverified |
| Version 1 initial-band checks | Existing source and tests identify the applicable 2017 edition |

Version 2 implementation and compatibility claims require the actual text and a source-grounded comparison. The reference toolkit revision `f9f63a3831fe4feb5ac28fbbb2d2ff127f2b5415` is a 2022 artifact and does not establish 2024 conformance. [Reference repository](https://github.com/janus-uw/reference/tree/f9f63a3831fe4feb5ac28fbbb2d2ff127f2b5415)
