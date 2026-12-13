# Hop Count deletion reports over UDP

The [native fixture](BundleHopLimitReport.test) uses three IPv4 hosts
on two PPP links. A raw sender at the source offers a CRC-32C whole
bundle at 0.2 s. The relay has one configured local service, an
outgoing contact to the sink at 0.8 s, and a separate return contact
to the source node at 0.6 s. The source BPA accepts administrative
bundles for `dtn://sensor/` and delivers the decoded indication to
the probe.

```mermaid
sequenceDiagram
    participant S as Source wire sender
    participant R as Relay BPA
    participant C as Source report consumer
    participant D as Destination
    S->>R: Bundle with count 25, limit 24
    Note over R: Reject subject and generate deletion reason 9
    S->>R: Repeat the same over-limit bundle
    R->>C: One status report on the reverse contact
    opt Later valid copy
        S->>R: Same identity with count 23
        R->>D: Count 24 on the forward contact
    end
```

The subject identity is `dtn://sensor/`, creation time 1000 ms and
sequence 0. Its first arrival occurs at 0.201984 s. The report
asserts deletion at DTN time 1201 ms with reason 9, includes the
subject identity, and has no fragment extent. The test compares
the full submitted 90-byte report against an independently checked
CBOR and CRC-32C wire image. The source indication checks the same
fields, including `reasonCode=9` and `lifetimeExpired=false`.

| Case | Stimulus | Expected result |
|---|---|---|
| 0 | Relay receives count 25 with limit 24 twice. Reception, forwarding, and deletion reports are enabled and requested. | One reason 9 report, no reception or forwarding report, no subject forwarding. |
| 1 | The destination is the relay's local registered service and the count equals the limit. | One local delivery and no deletion report. |
| 2 | Count 25 arrives without a deletion report request. | No report or delivery. |
| 3 | Count 25 requests a report, but reporting is disabled at the relay. | No report or delivery. |
| 4 | The over-limit Hop Count CRC is corrupt. | Refusal without a report. |
| 5 | The destination is remote and count equals the limit. | Refusal without a deletion report. |
| 6 | Two over-limit offers are followed by count 23 with the same identity. | One deletion report, then one forward with count 24 and one sink delivery. |
| 7 | The report-subject cap is zero. | No deletion report. |
| 8 | Two distinct over-limit identities arrive with the cap set to one. | One report and one counted refusal. |
| 9 | An over-limit bundle targets the relay's local service. | One reason 9 report and no delivery. |
| 10 | The over-limit subject's lifetime expired before its arrival. | Refusal without a reason 9 report. |
| 11 | Remote over-limit input reaches a relay with Hop Count forwarding disabled. | Refusal without a deletion report. |

All 12 cases passed with the updated debug and release libraries.
For the matched parent comparison, the fixture was compiled with the
parent codec, agent and store headers. Its new reason-field checks
were omitted because the old indication has no such field. The
preserved `42f5c43fba` release library failed case 0 because it
returned no report. It passed the local equality control in case 1.
The parent artifacts are in
`/opt/workspace-opt/inet-hop-limit-report.CGc05w/parent-case-{0,1}.log`.

[RFC 9171 §§4.4.3 and 5.10](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.3)
defines the threshold and deletion procedure.
