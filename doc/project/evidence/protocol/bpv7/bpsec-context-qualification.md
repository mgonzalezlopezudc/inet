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
published results. Swapping the targets or the results alone causes both
checks to fail. Reordering both lists together preserves the pairing.
Changing only the primary lifetime or advancing the age from 300 ms to
301 ms invalidates only the result for that target.
[RFC 9173 §A.3.3](https://www.rfc-editor.org/rfc/rfc9173.html#section-a.3.3).

For native admission of this multi-target profile, the codec would need
to resolve each listed block number to one existing block, require unique
integrity operations, and map each result by its position in the target
list. It would also need explicit support for the example's SHA variant,
scope, and security source. A bounded destination profile that requires
both targets would admit the bundle only after both operations succeed.
The receive tests would need missing and repeated target cases, mismatched
target and result counts, and a bundle whose first result passes while the
second fails.
[RFC 9172 §§3.3–3.6](https://www.rfc-editor.org/rfc/rfc9172.html#section-3.3) · [RFC 9173 §3](https://www.rfc-editor.org/rfc/rfc9173.html#section-3).

A relay that needs to advance Bundle Age must qualify its handling of a
BIB that covers the age value. Re-encoding the Age block and updating
its CRC would still invalidate the original HMAC. The verifier's age
mutation supplies a negative control for that boundary. Forwarding a
bundle protected this way requires an explicit security policy for
mutable targets and an independent forwarding test.
[RFC 9172 §6](https://www.rfc-editor.org/rfc/rfc9172.html#section-6).

## Native whole-bundle protection

The optional `BundleSecurity` feature links OpenSSL. A configured
security module selects one fixed peer and mode. Integrity uses
BIB-HMAC-SHA-384. Confidentiality uses BCB-AES-128-GCM with a
configured per-sender nonce prefix and an increasing counter retained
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

The profile keeps the ordinary in-memory store representation and
protects egress. It covers a single payload target at the configured
destination. Key management, protection at rest and secured
forwarding, multiple security targets, fragments and administrative
bundles are outside this profile.
