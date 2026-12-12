# BPv7 delivery status reports

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U9-C6](../../../../../plan/pending/u9-delay-tolerant-networking.md#u9-c6--plan-qualify-optional-tcpclv4-and-bp-compliance-completion)

The opt-in profile handles one type-1 administrative record for
successful local delivery of a whole bundle. A producer requests a
delivery report and can separately request its DTN timestamp. The
agent uses its administrative endpoint as report-to. The reporting
agent generates the report after handing the ADU to its registered
local service. TCPCL acknowledgment and storage alone do not trigger
a report. [RFC 9171 §§5.7 and 6.1.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-6.1.1).

The report is a separate CRC-32C bundle with its own lifetime,
identifier and storage admission. It carries the original source
and creation timestamp, including the sequence number. The report
sets the delivery assertion and uses reason code zero. Its
administrative bundle requests no further report. A receiver reports
the decoded subject metadata through `deliveryReportOut`. Both
`dtn` and `ipn` administrative endpoints are supported.
[RFC 9171 verified erratum 8525](https://www.rfc-editor.org/errata/eid8525).

The [native UDP fixture](../../../../../tests/protocol/dtn/BundleDeliveryReport.test)
stores the subject before the local registration activates at
3.25 s. A separate reverse contact opens at 5 s. Independently
encoded administrative wire vectors check both endpoint schemes
and reports with and without a timestamp. Other cases cover
duplicate subject reception, disabled generation, an unrequested
report, expiry before delivery, report expiry while waiting for
the return contact and report-store refusal. All eight cases passed
in debug and release.

Store and duplicate state follow the agent's existing volatile lifecycle.

## Reception after admission

The optional
`enableReceptionReports` profile emits it after successful whole-bundle
store admission, before local service delivery. That boundary keeps
invalid or refused input and duplicate admissions from generating a
report. The source requests it with `BundleRequest.requestReceptionReport`
and reads the validated administrative indication on `receptionReportOut`.
The report uses reason zero and includes reception time only if requested.
The debug and release UDP fixture checks independent wire bytes with
and without the timestamp, retransmission in a second contact, disabled
generation and capacity refusal. The existing delivery cases remain in
the same fixture. [RFC 9171 §5.6](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.6).

## Confirmed forwarding and lifetime expiry

The `enableForwardingReports` profile emits a forwarding assertion after
the first valid final TCPCL acknowledgment for a retained whole bundle
that requested it. A partial acknowledgment, a refusal and a UDP
submission do not trigger this report. The TCPCL fixture checks the
confirmed transfer and the store-refusal control. The codec fixture
checks the independently encoded forwarding assertion.
[RFC 9171 §5.4.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.4.1).

The `enableDeletionReports` profile generates a deletion assertion with
reason 1 when a retained whole bundle expires locally and requested it.
The store collects eligible subjects as it removes their records. Later
scans of the same store cannot generate a second report. Successful
delivery consumes the retained record, while a node that retains a
forwarded copy can later report expiration of that copy. Stop and crash
discard volatile state without generating these reports. The UDP fixture
checks a source-local report, a remote report with independent wire bytes
and no delivery after expiry. Producers can request either report and
receive the resulting indication through `dispositionReportOut`.
Fragment reports and other deletion reasons remain outside this profile.
[RFC 9171 §§5.5 and 5.10](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.10).
