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
The whole-data profile also supports reason 9 for Hop Count,
reasons 6 and 7 for opt-in static UDP routing deletion, and reason 10
when a BPA residence override causes earlier expiry.
[Static UDP dispositions and controls](duplicate-and-retention-research.md#forwarding-failure-and-deletion).
[RFC 9171 §§5.5 and 5.10](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.10).

## Fragment reception and forwarding

The reception and forwarding settings also apply to CRC-32C fragments.
The administrative bundle carries a six-field status record. Its last two
fields identify the subject fragment by its offset and payload length.
The agent exposes these fields on the existing reception and disposition
indications. The fragment extent belongs to the subject of the report.
The administrative bundle itself remains whole.

Reception reports follow successful admission of new material for local
reassembly, a new relay record, or an atomically admitted set of child
fragments. In the last case the report names the received parent, while
the emitted children retain the request flags. A final TCPCL acknowledgment
reports forwarding of its stored fragment once. Duplicate input, repeated
forwarding completion, and refused transfers generate no additional
report. The delivery assertion applies to whole bundles.
[RFC 9171 §§5.4.1, 5.6, 6.1.1 and 6.2](https://www.rfc-editor.org/rfc/rfc9171.html#section-6.1.1).

The UDP fixture replays three fragments in a second contact and receives
three distinct reception reports and one ADU delivery. The relay fixture
checks the received parent and emitted child extents. The TCPCL fixture
checks three forwarding indications, repeated completion, and resource
refusal. The codec fixture verifies independent CBOR vectors for timed
and untimed reports and malformed extents.

## Retained fragment expiry

Source and relay records with a deletion report request generate a
lifetime-expired assertion when the store removes them. Each report names
the expired record's fragment offset and payload length. Relay
refragmentation preserves the request on its children. The parent
tombstone holds only duplicate state. This profile covers records in
the bundle store.
[RFC 9171 §§5.5, 5.10 and 6.1.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-6.1.1).

The UDP fixture expires three source fragments and five relay fragments
from the same five-byte ADU. It checks all eight extents and their expiry
timestamp, a repeat arrival at the relay, and a separate shutdown with
three retained fragments and zero deletion reports. The codec fixture
checks the timed deletion record against an independent CBOR vector.

## Incomplete reassembly expiry

When deletion reports are enabled, a fragment that contributes new
material to an incomplete local assembly can retain its original
report subject. An exclusive lifetime expiry clears the assembly and
generates the selected reports with the original fragment extent.
An independent per-agent cap, `maxReassemblyReportSubjects`, bounds
the number of retained subjects. Reaching that cap counts a report
refusal and leaves material admission unchanged.

A replay that adds no material reserves no subject. Complete reassembly
releases the fragment subjects, including when a passive registration
delays ADU delivery. Stop and crash clear the metadata under the
existing volatile lifecycle policy.
[UDP reviewer controls](../../../../../tests/protocol/dtn/bundle-reassembly-expiry-reports.md).
All nine DTN protocol fixtures and the bundle codec and store fixtures
passed in debug and release.
The parent release fails the new incomplete-assembly case because it
emits no destination expiry reports. The existing retained-record and
shutdown controls still pass on the parent.

## Hop Count deletion

The existing `enableDeletionReports` setting also enables reason 9
for an accepted wire format whose validated Hop Count is strictly above
its limit. The subject must be an unexpired, unprotected whole data
bundle addressed to a configured local service, or received by an
enabled static Hop Count relay. It must request a deletion report.
The agent refuses the offending copy before normal storage, forwarding
or delivery. At equality the local agent can deliver. A static relay's
equal-limit forwarding guard generates no Hop Count report.
[RFC 9171 §§4.4.3, 5.10 and 6.1.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.4.3).

The agent reserves the first report attempt's subject identity until
that subject's exclusive expiry. The independent `maxHopLimitReportSubjects`
cap bounds this state. Exhausting it counts a refused report.
The reservation prevents repeated attempts even if the report itself
cannot enter the store. It leaves normal bundle duplicate state
available for a later valid copy. Stop and crash clear the reservation.
Malformed, expired or disabled-profile input and subjects without a
deletion request produce no report.

The report uses its own administrative bundle identity and the
requested subject timestamp semantics. The disposition indication
exposes reason 9 through `reasonCode`; `lifetimeExpired` continues to
identify reason 1. Forwarding reports use reason 0.
The native fixture passed all 12 cases in both debug and release.
The existing lifetime and forwarding fixtures also checked that
the consumer sees reason 1 and reason 0 respectively.
[Native Hop Count report cases](../../../../../tests/protocol/dtn/bundle-hop-limit-report.md).
