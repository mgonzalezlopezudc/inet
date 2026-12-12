# Fixed-pipe vector-based forwarding candidate

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U8-C3](../../../../../plan/pending/u8-underwater-routing.md#u8-c3--underwater-add-selected-vector-based-forwarding-profile)

The candidate uses the fixed source-to-target pipe and the self-adaptation
rule in [Xie et al., §3.2 and Definition 1](https://doi.org/10.1155/2010/195910).
Source `S` and target `T` stay fixed for a record. Each relay replaces
the previous forwarder `F` with its own configured position estimate.
At candidate `A`, let `p` be perpendicular distance to the source-target
axis, `d = |A−F|`, and `q = dot(A−F, T−F) / |T−F|`. The paper's
suitability value is `p/W + (R−q)/R`, where `W` is pipe radius and `R`
is forwarder range. Equation 1 uses the square root of that value times
a configured delay, plus `(R−d)/v`. The duplicate threshold divides
the initial threshold by `2^n` after `n` distinct additional forwarders.

The proposed static research profile admits equality at the pipe edge,
requires the candidate projection within the source-to-target span, and
requires positive projected progress from (F) toward (T). Reject a
degenerate axis, a forwarder at the target, an out-of-range last hop and
unsupported or inconsistent record metadata before updating history.
Use configured position estimates in one local frame. Test a biased
estimate by moving the reported position across the pipe edge while
keeping the link geometry the same.

```mermaid
flowchart LR
    S["Source (0,0)"] --- B["Candidate B (40,0)"] --- A["Candidate A (45,0)"] --- T["Target (100,0)"]
    G["Configured estimate (40,10)"] -. "On the pipe edge" .- B
```

In the candidate wire layout, use a distinct algorithm code. Keep the
common prefix through the 8-byte creation tick. Replace the depth field
with source, target and forwarder triples, each of three signed network-order
32-bit millimetre coordinates. Keep the 2-byte payload length after the
triples, for a 62-byte header. The source and target triples join creation
time and payload in same-record conflict checks. The previous-forwarder
triple changes on each relay. Count additional forwarders once by their
accepted UDP peer identity, including copies received at the timer tick
before the forwarding event. Keep the initial timer and hop budget and
reevaluate the minimum suitability when the timer fires. Positive
progress is required when admitting a new candidate. For an already
pending candidate the duplicate may come from in front of it. Score that
duplicate using signed projected progress, provided the forwarder is
within range and its direction to the target is defined. The bounded
history and existing expiry stay with the UDP forwarder.

For (W=10) m, (R=50) m, (v=1500) m/s and delay factor 0.5 s, the
on-axis candidates at 45 m and 40 m have suitability 0.1 and 0.2.
Their holds are approximately 161.447 and 230.273 ms. With a 0.3 threshold,
the weaker candidate still has minimum suitability 0.2 after hearing
the stronger relay. The new threshold is 0.15, so the weaker candidate
suppresses its copy. A candidate at (40,10) lies on the pipe boundary.
Moving its estimate to (40,11) makes it ineligible.

## Exact admission boundaries

The proposed profile bounds each signed coordinate to ±100,000,000 mm
from the configured local origin. Convert once at the API boundary,
rounding to the nearest millimetre with ties away from zero. Reject a
nonfinite or out-of-domain input before conversion. Use exact integer
geometry for eligibility on the resulting grid. For vectors
`axis = T−S`, `offset = A−S`, `hop = A−F` and `toward = T−F`, require

- `0 <= offset · axis <= axis · axis` and a nonzero axis.
- `|offset × axis|² <= W² |axis|²`, including equality.
- `|hop|² <= R²`, including equality.
- `hop · toward > 0` for a new relay candidate.

Use the same positive bound of 100,000,000 mm for the range and pipe
radius. Signed 128-bit intermediates suffice. A component difference is
at most 200,000,000 mm, so the sum of three squared cross-product
components is at most `1.92e34`, below the signed 128-bit maximum.
For a pending relay, evaluate a valid in-range duplicate's signed
progress for its suppression score and keep the first scheduled time.
Use floating point for the score and hold duration only after the
exact admission checks. Compare independent timer vectors within one
simulation tick, using a fixed tick resolution for the fixture.

The implementation applies a strict score threshold and retains one
score per IPv4 forwarder. The native fixture checks both sides of
the receive-before-hold boundary and confirms one sink receipt under
short airtime. It varies the configured estimate at the pipe and hop-range
boundaries while keeping physical positions constant.
[Implementation and fixture](../../../../../tests/protocol/underwaterrouting/vbf.md).
