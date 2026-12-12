# Bounded local BPv7 fragment reassembly

`BundleProtocolAgent.maxReassemblyBytes` enables local reassembly
for CRC-32C bundles with a nonzero creation timestamp and the payload
as their sole canonical block. The agent groups accepted fragments by
source node and creation timestamp, including the timestamp sequence.
Each group must agree on destination, total ADU length and expiry.
The decoder validates both CRCs and every fragment extent before the
agent allocates reassembly storage. [RFC 9171 §§4.3.1 and 5.9](https://www.rfc-editor.org/rfc/rfc9171.html#section-4.3.1).

The first arrival contributes bytes wherever the ADU has no material
extent. Later fragments contribute only uncovered bytes. Delivery
requires every byte and an active local service, and works even when
the offset-zero fragment arrives last. A compatible complete bundle
can also fill the remaining positions. The agent releases the ADU
buffer after delivery and retains its identity through the exclusive
expiry tick. [RFC 9171 §5.9](https://www.rfc-editor.org/rfc/rfc9171.html#section-5.9).

The configured ADU-byte budget bounds allocated payload storage. A
coverage bitmap accompanies each allocation. `maxReassemblies`
bounds the combined number of active and completed entries. Expiry
releases incomplete entries and tombstones. Lifecycle stop or crash
discards volatile state. This profile covers reassembly at configured
local services. Source fragmentation, forwarding fragments, and
extension blocks on fragments require further work.

The [native fixture](../../../../../tests/protocol/dtn/BundleReassembly.test)
injects independent CBOR and CRC-32C vectors at the bundle ingress.
It sends `CDE` at offset 2 before `ABZ` at offset 0 and expects
`ABCDE`. It also exercises delayed service registration, arrival at
exclusive expiry, inconsistent lengths, invalid extents, conflicting
flags, a bad CRC, replay after release and separate byte and entry
bounds.
