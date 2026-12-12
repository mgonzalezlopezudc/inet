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

Production BPSec still needs policy-bound key selection, canonical
block input, security-block validation and authenticated disposition
before BPA store admission. The current BPA retains its rejection
of secured bundles.
