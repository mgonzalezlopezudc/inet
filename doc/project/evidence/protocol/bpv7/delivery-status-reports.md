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

Reception, forwarding, deletion, and fragment status reports are
outside this profile. Store and duplicate state follow the agent's
existing volatile lifecycle.
