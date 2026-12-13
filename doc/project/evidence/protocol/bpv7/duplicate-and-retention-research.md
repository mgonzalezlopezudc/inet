# Previous Node duplicates and forwarding retention

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U9-C6](../../../../../plan/pending/u9-delay-tolerant-networking.md#u9-c6--plan-qualify-optional-tcpclv4-and-bp-compliance-completion)

## Converging copies on the research parent

The source node ID and creation timestamp identify a whole bundle.
Forwarding can replace or remove Previous Node without changing
that identity. At research parent `d8d7852282`, INET's store compared
the entire retained wire for an existing identity. A native TCPCL endpoint maps a store duplicate
to the TCPCL `COMPLETED` refusal and a conflict to `NOT_ACCEPTABLE`.
The store has only a tombstone after local delivery and then cannot
compare the original content. [RFC 9171 §§4.2.7 and 5.4](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.7) · [RFC 9174 §5.2.4](https://www.rfc-editor.org/rfc/rfc9174.html#section-5.2.4) · [Store](../../../../../src/inet/applications/dtn/BundleStore.cc) · [TCPCL mapping](../../../../../src/inet/applications/dtn/tcpcl/BundleTcpCla.cc).

The [native research fixture](BundleDuplicatePolicy.test) targets that
parent library and feeds the same
accepted wires to the production store and a test-local comparison.
The comparison first decodes and validates the incoming offer, checks
identity, and omits only the decoder-validated type-6 span from each
wire. The two independent Previous Node blocks contain `ipn:23.0`
and `ipn:24.0`. The latter crosses the CBOR one-byte integer boundary
and occupies one more byte. The full store, with room for one record,
retains its first wire and exclusive expiry throughout the comparison.

| Stimulus | Current store | Test-local comparison |
|---|---|---|
| Identical wire | Duplicate | Duplicate |
| Different previous node, including an otherwise identical Hop Count block | Conflict | Duplicate |
| Previous Node present on only one offer, in either order | Conflict | Duplicate |
| Same identity with a different payload, report request with report-to EID, or preserved flag bits | Conflict | Conflict |
| Same identity with a missing Hop Count block | Conflict | Conflict |
| Invalid Previous Node CRC | Invalid | Invalid |
| Different previous node at 3000 ms, the last valid tick | Conflict | Duplicate |

Both mode runs passed the 11 comparisons and a separate lifecycle
control. After local release the store suppresses the retained-identity
offer while leaving zero wire records. At 3001 ms it removes the
tombstone before rejecting the expired offer.

The native follow-up keeps comparison in `BundleStore`, with span
validation in `BundleEncoding`. Accepted bundles with the same
identity are compared across the spans outside the type-6 block
without copying the wire. The store keeps the first wire, disposition
markers, expiry and reporting state. [Store regression](../../../../../tests/unit/BundleStore_1.test).

The store regression checks changed and absent Previous Node blocks,
including an order change relative to Hop Count. It exercises the
last valid tick with the store full and checks that the original
bytes and lifetime remain intact. The updated debug and release
libraries passed. The same test built with the parent store header
and release library failed its new duplicate assertion.

Plain CRC representation differences, Age and Hop Count changes,
fragments, and protected offers require separate policy decisions.
Ignoring Age without a
retention decision could retain an earlier expiry estimate after a
new path supplies a different age. Ignoring Hop Count wholesale would
also hide a change to the original limit.
The preserved-flag control documents a residual wire-image policy.
The RFC requires receivers to ignore unrecognized processing flags.
This research comparison leaves their treatment in duplicate
classification for a separate decision.
[RFC 9171 §§4.2.3–4.2.4](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.2.3).

## Forwarding failure and deletion

The wire reason identifies a deletion event, independently of local
admission refusal or a convergence-layer disposition. A missing
static route is distinct from a routed peer with an empty contact list,
and from a configured contact that opens after expiry. In the native
[configured contacts fixture](../../../../../tests/protocol/dtn/BundleContacts.test),
the first bundle requests a 40 s lifetime from simulation time 1 s.
Run case 6 to 42 s, then repeat with the overrides below.

| Control | Sensor app overrides | Debug and release |
|---|---|---|
| Route configured with no contact | Case 6 defaults | One acceptance, one 59-byte expiry, zero submissions |
| No route with a live contact | `routes=""`, `contacts="0 5 10"` | One acceptance, one 59-byte expiry, zero submissions |
| Route configured with a late contact | `contacts="0 45 50"` | One acceptance, one 59-byte expiry, zero submissions |

Each override uses the full `*.sensor.app[0]` parameter path. Use
`-r 6 --sim-time-limit=42s` and a distinct scalar file per control.
The default runtime reports an actual lifetime expiry in every case.
The opt-in policies add a separate terminal disposition for a missing
static route or the absence of an eligible timely contact.
[RFC 9171 §§5.4.1–5.5 and 5.10](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.4.1) · [IANA status reason registry](https://www.iana.org/assignments/bundle#status-reason).

When forwarding is contraindicated, the BPA decides whether to
declare failure or wait for another opportunity. Once it declares
failure, it may first try returning the retained bundle to the
Previous Node. The node clears the forwarding retention constraint
if it is a member of the destination endpoint. Otherwise it deletes
the bundle using the contraindication reason. A return based on the
first-wire duplicate policy would use the first retained copy's
Previous Node.
[RFC 9171 §§5.4.1–5.4.2](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.4.1).

| Candidate | Trigger to qualify | Control |
|---|---|---|
| Hop limit exceeded, reason 9 | Implemented for a validated plain whole data bundle strictly above its limit. | A local recipient accepts at the limit. The equal-limit forwarding guard, disabled forwarding profile and invalid CRC do not cause reason 9. [Implementation evidence](delivery-status-reports.md#hop-count-deletion) |
| No known route, reason 6 | `deleteOnNoKnownRoute` declares forwarding failure when there is no configured static route. | A route with a later usable contact survives. [Native UDP fixture](../../../../../tests/protocol/dtn/bundle-no-route-report.md) |
| No timely contact, reason 7 | `deleteOnNoTimelyContact` requires a known next hop and no remaining paced submission time strictly before expiry and window close. | A contact at the last valid tick remains eligible. A prior local submission or deterministic refusal preserves lifetime handling, including after a CLA-only restart. [Native fixture](../../../../../tests/protocol/dtn/bundle-no-timely-contact-report.md) |
| Traffic pared, reason 10 | `maxDataBundleResidence` optionally caps an admitted unprotected whole data bundle's remaining lifetime at the BPA. Expiry at the shorter cap produces reason 10. | The original expiry produces reason 1, including a tie with the cap. A pared identity stays reserved until the original expiry. [Native fixture](../../../../../tests/protocol/dtn/bundle-traffic-pared.md) |

Before adding another reason, carry it through the typed assertion,
independent wire vectors and the consumer indication. Let the BPA
commit deletion and collection of an eligible report subject once.
The CLA supplies local feasibility or transfer dispositions. Verify
request and generation gates, exact retention release, bounded
report admission, no report loops, and precedence when expiry and
a terminal forwarding decision coincide. Both static UDP policies
are off by default and apply to admitted whole unprotected data for a
remote destination. The BPA owns deletion, retains a distinct
identity-only routing-deletion disposition until expiry, and generates
a report only when enabled and requested. The bounded profile omits
the optional return to the Previous Node.
[RFC 9171 §§4.4.3, 5.10 and 6.1.1](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.10).
