# BPv7 no timely contact over static UDP

[BundleNoTimelyContactReport.test](BundleNoTimelyContactReport.test) uses a native source BPA, static UDP CLA and a wired next hop. The source originates a 799 ms lifetime bundle at 200 ms, so the first invalid simulation tick is 1 s. The probe checks the public producer result, local UDP submission times and the deletion report indication. [BundleEncoding_1.test](../../unit/BundleEncoding_1.test) independently checks the reason-7 CBOR payload and rejects the reason on a forwarding or fragmented deletion assertion.

| Case | Contact and policy | Outcome |
|---|---|---|
| 0 | Known route, empty schedule | Delete at admission with reason 7 |
| 1 | Next contact opens at 1 s | Delete at admission with reason 7 |
| 2 | Next contact opens at 999999999 ns | Submit at that tick, then expire with reason 1 |
| 3 | Missing route, only reason 7 enabled | Expire with reason 1 |
| 4 | One usable window and no subsequent contact | Submit once, then expire with reason 1 |
| 5 | First window exhausted by pacing, second window usable | Submit both data bundles, each via a different window |
| 6 | First window exhausted by pacing, no second window | First submission survives, second bundle is deleted with reason 7 |
| 7 | Both policies enabled, route exists and window already closed | Delete with reason 7 |
| 8 | Both policies enabled, route absent | Delete with reason 6 |
| 9 | Timely contact, then a size refusal | Expire with reason 1 |
| 10 | Reason 7 enabled, reporting disabled and unrequested | Delete with reason 7 and emit no report |
| 11 | CLA-only restart after a UDP submission and window closure | Retain the prior outcome and expire with reason 1 |
| 12 | CLA-only restart after a size refusal and window closure | Retain the refusal and expire with reason 1 |

All 13 runs passed with both debug and release libraries. With attempt history stored only in the CLA, cases 11 and 12 produced reason 7 at the 500 ms restart. With attempt history stored on the BPA record, both cases produced reason 1 at 1 s.

Reason 7 depends on a local submission opportunity. It compares current time, the next pacing opportunity and the window opening against both the exclusive closing time and the stored exclusive expiry. A prior UDP submission has an unknown transfer outcome. A local size or age refusal has its own disposition. In these cases the fixture's policy retains the bundle until ordinary expiry. The policy covers whole, unprotected data on a dedicated static UDP BPA. The profile uses the RFC's option to omit a return to the Previous Node.
[RFC 9171 §§5.4.1–5.5 and 5.10](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.4.1) · [IANA status reason registry](https://www.iana.org/assignments/bundle#status-reason).
