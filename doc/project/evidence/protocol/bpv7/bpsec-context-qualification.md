# BPSec default context qualification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U9-C6](../../../../../plan/pending/u9-delay-tolerant-networking.md#u9-c6--plan-qualify-optional-tcpclv4-and-bp-compliance-completion)

The independent [context verifier](verify_bpsec_contexts.py) reproduces
the published payload HMAC results with scope zero and scope seven.
Separate mutations of the scope byte, primary block, target header,
security header and payload change the scope-seven result. With AES
enabled, the verifier reproduces the AES-128-GCM ciphertext and tag,
decrypts the original payload and rejects changed associated data
and a changed tag. [RFC 9173 §§A.1, A.3 and A.4](https://www.rfc-editor.org/rfc/rfc9173.html#appendix-A).

Run `python3 -B doc/project/evidence/protocol/bpv7/verify_bpsec_contexts.py --aes`
from the checkout root. The HMAC checks use the Python standard
library. The AES check uses `cryptography` 46.0.5 in the recorded
run. The verifier uses the public RFC keys and does not add a C++
dependency.

## Multi-target integrity vector

The verifier also constructs the scope-zero inputs for the primary block
and Bundle Age block in RFC 9173 Appendix A.3.3. Their block numbers are
0 and 2, respectively. Independent HMAC-SHA-256 calculations match both
results when the primary input uses the raw CBOR array. The verifier
also reproduces the published primary hash over the extra byte-string
wrapper identified in reported erratum 9192. With the canonical inputs,
swapping targets or results alone causes both checks to fail. Reordering
both lists together preserves the pairing. Changing the primary lifetime
or advancing the age from 300 ms to 301 ms invalidates only the result
for that target. [RFC 9172 §4](https://www.rfc-editor.org/rfc/rfc9172.html#section-4) · [RFC 9173 §A.3.3](https://www.rfc-editor.org/rfc/rfc9173.html#section-a.3.3) · [Reported erratum 9192](https://mailarchive.ietf.org/arch/msg/dtn/lxsq7lJOxZxyFhU5PPDB9iUv_UE/).

A relay that needs to advance Bundle Age must qualify its handling of a
BIB that covers the age value. Re-encoding the Age block and updating
its CRC would still invalidate the original HMAC. The verifier's age
mutation supplies a negative control for that boundary. Forwarding a
bundle protected this way requires an explicit security policy for
mutable targets and an independent forwarding test.
[RFC 9172 §§5.1.2 and 7](https://www.rfc-editor.org/rfc/rfc9172.html#section-5.1.2).

## Native whole-bundle protection

The optional `BundleSecurity` feature links OpenSSL. A configured
security module selects one fixed peer and mode. The `integrity` mode uses
BIB-HMAC-SHA-384 with the payload as its sole target. The `confidentiality`
mode uses BCB-AES-128-GCM with a configured per-sender nonce prefix and
an increasing counter retained
across application restart. Both modes use scope seven. The BPA
binds the primary and security source to the configured endpoint and
verifies the protected payload before admitting it. A configured
receiver refuses a bare bundle. The BCB wire payload omits its CRC,
and the local acceptor reconstructs the ordinary bundle only after
successful decryption. [RFC 9172](https://www.rfc-editor.org/rfc/rfc9172.html) · [RFC 9173 §§3 and 4](https://www.rfc-editor.org/rfc/rfc9173.html#section-3).

The [optional native fixture](BundleProtection.test) checks independent
outbound wire images over real UDP contacts. A repeated BIB offer
is byte-identical. A repeated BCB offer uses a fresh nonce and
still results in one ADU delivery. Separate controls exercise wrong
keys, bare input, modified ciphertext, and an altered plaintext
payload with its CRC recomputed. The seven cases passed in debug
and release. Enable `BundleSecurity` with `opp_featuretool` before
building and running the fixture.

### Primary block and payload integrity

The opt-in `primaryAndPayloadIntegrity` mode produces a single
BIB-HMAC-SHA-384 with scope seven for block 0 (primary) and block 1
(payload). Both targets have CRC type zero on the wire and the BIB has
CRC-32C. Each target has its own HMAC. The primary target's input
includes the BIB header fields and the canonical primary block's
deterministic CBOR array. The payload target's input includes the
canonical primary block, payload and BIB header fields, and the CBOR
payload byte string. [RFC 9172 §§3.3–3.6](https://www.rfc-editor.org/rfc/rfc9172.html#section-3.3) · [RFC 9173 §§3.7–3.8](https://www.rfc-editor.org/rfc/rfc9173.html#section-3.7).

The acceptor requires both target numbers exactly once and pairs each
target with the result at the same list position. It binds the BIB source
and primary source to the configured peer, and the primary destination to
the local endpoint. Both HMAC checks must pass before the BPA admits the
bundle and reconstructs its ordinary CRC-protected store representation.

The independent verifier's `--two-target-vectors` option emits the wire
vectors used in the native fixture. The fixture checks the sender's wire
image, paired reordering, swapped results, changed primary and payload
values, a valid first result followed by an invalid second result, a
wrapped-primary result with a valid payload result, missing or repeated
targets, mismatched result counts, an unknown target, a mismatched
security source, a wrong key, and incompatible mode settings
in both directions. Accepted retransmissions deliver one ADU. Refused
offers report rejection for each transmission.

All 22 native cases passed in debug and release, including seven legacy
controls. The test executables linked the matching INET libraries and
compiled the production OpenSSL provider directly into each runner.

The native modes cover directly addressed whole data bundles. Mutable
extension targets, key management, protection at rest, secured forwarding,
fragments and administrative bundles remain outside the profiles.
