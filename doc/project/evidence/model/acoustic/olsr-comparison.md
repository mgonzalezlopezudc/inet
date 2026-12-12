# Matched underwater OLSR and AODV probe

> **Kind:** measurement · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U8](../../../../../plan/pending/u8-underwater-routing.md)

The [verification script](verify_olsr_comparison.sh) builds the
[pinned INETMANET OLSR model](https://github.com/aarizaq/inetmanet-4.x/tree/86db38c5b3a47e0c484afe4c96f5d2a4c5eab507/src/inet/routing/extras/olsr)
outside the INET source tree. Its compatibility adapter rejects calls
to the fork's unavailable direct-packet injection API. The exercised
proactive routing path sends control traffic through UDP and does not
call that API. The probe leaves the fork code in the isolated
directory.

The fork has no serializer for its OLSR control chunk. Both routing
profiles therefore run with typed acoustic packets and UDP checksums
disabled. The comparison uses the same acoustic geometry, bitrate,
declared packet lengths, and nine offers over 45 s with seed zero.
This tests routing behavior on the modeled acoustic path. Wire
serialization and interoperability remain unqualified.
[RFC 3626](https://www.rfc-editor.org/rfc/rfc3626.html).

| Routing profile | Relay | Offers | Deliveries |
|---|---|---:|---:|
| OLSR | Connected | 9 | 6 |
| AODV | Connected | 9 | 9 |
| OLSR | Out of range throughout | 9 | 0 |
| AODV | Out of range throughout | 9 | 0 |
| OLSR | Moves out of range at 24–24.1 s | 9 | 3 |

The OLSR loss fixture installed the source's route to the sink
through the relay at 5.809652225 s. The last withdrawal occurred
at 28.918155529 s. The route recorder identifies the relay as
the IPv4 next hop in both records. Run
`bash doc/project/evidence/model/acoustic/verify_olsr_comparison.sh`
from a built debug INET checkout to rebuild the isolated model
and recheck the counts and route changes.
