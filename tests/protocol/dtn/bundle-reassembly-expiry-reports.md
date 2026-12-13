# Expiry reports for incomplete bundle reassembly

The UDP fixture uses a five-byte ADU split into fragments with offsets
0, 2 and 4 and payload lengths 2, 2 and 1. Its expiry is at DTN time
6501 ms, corresponding to simulation time 5.501 s. The source retains
its own copies and separately receives the destination's reports.

```mermaid
sequenceDiagram
    participant S as Fragment source
    participant R as Destination agent
    S->>R: Fragment at offset 0 at the first contact
    S->>R: Fragment at offset 2 one second later
    S->>R: Replay of offset 0 in a second contact
    Note over R: Incomplete ADU expires at 5.501 s
    R->>S: One expiry report per retained subject on the reverse contact
```

| Case | Expected destination behavior |
|---|---|
| 16 | Report exactly offsets 0 and 2, each with payload length 2. The replay adds no report subject. |
| 17 | With one metadata slot, report offset 0 and count one report refusal. The second fragment still contributes material. |
| 18 | Shutdown discards the incomplete assembly before expiry and generates zero reports. |
| 19 | The third fragment completes the ADU. Delivery succeeds and the destination generates zero expiry reports for its former fragments. |

The wire and application checks confirm the reason, subject creation
timestamp, fragment extent and expiry timestamp of every returned
administrative record.

All 20 delivery-report cases passed in debug and release. On parent
release `54548f1ffd`, the retained-record and shutdown controls and the
complete-assembly case passed. The incomplete-assembly case failed its
report oracle with zero destination reports. The updated destination
emitted two reports with the default cap, and one report with one
counted refusal when the cap was one.

[Protocol test](BundleDeliveryReport.test) · [RFC 9171 §§5.5 and 6.1.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.5).
