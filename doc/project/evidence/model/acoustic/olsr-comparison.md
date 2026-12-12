# Matched underwater OLSR and AODV probe

> **Kind:** measurement · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U8](../../../../../plan/pending/u8-underwater-routing.md)

The [verification script](verify_olsr_comparison.sh) builds the
[pinned INETMANET OLSR model](https://github.com/aarizaq/inetmanet-4.x/tree/86db38c5b3a47e0c484afe4c96f5d2a4c5eab507/src/inet/routing/extras/olsr)
outside the INET source tree. Its compatibility adapter rejects calls
to the fork's unavailable direct-packet injection API. The exercised
proactive routing path sends control traffic through UDP and does not
call that API. The probe leaves the fork code in the isolated
directory.

The original comparison uses typed acoustic packets and disabled
UDP checksums. The raw comparison builds an isolated IPv4 serializer
for the fork's HELLO, TC and MID chunks, with computed UDP checksums
and raw bytes through both radios. Before each simulation, it checks
an independently constructed packet with all three messages, a high
packet sequence number and a malformed HELLO block length. Both
comparisons use the same acoustic geometry, bitrate, packet lengths
and nine offers over 45 s with seed zero. The measured counts and
route times match in both. The serializer covers the IPv4 model
subset used here. OLSR extensions and external-peer interoperability
remain outside the comparison.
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
`bash doc/project/evidence/model/acoustic/verify_olsr_comparison.sh raw`
from a built debug INET checkout to rebuild the isolated model
and recheck the wire vector, counts and route changes. Pass `typed`
to reproduce the original comparison.
