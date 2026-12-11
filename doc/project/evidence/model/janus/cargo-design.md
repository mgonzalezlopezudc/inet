# JANUS cargo investigation

> **Kind:** report · **Status:** partial · **Seal:** none · **Owns:** — · **Stands on:** [2017 source](../../protocol/janus/standards.md), [U1 plan](../../../../../plan/pending/u1-janus.md)

ANEP-87 Edition A Version 1 §2.1.10 specifies contiguous optional cargo and separate encoding and interleaving of baseline and cargo. Baseline bit 6 enables scheduling, bit 23 selects reservation with zero, and bits 24–30 select an Annex B time. The duration must be sufficient and non-excessive, but the clause does not quantify the excess. Section 2.1.5 recommends wake-up tones for reservation packets. The existing model exercises awake receivers and has no modeled wake-up signal. [ANEP-87, PDF pp. 18 and 22](https://jedi-sec.us/downloads/MISC_PDF/ANEP-87%20EDA%20V1%20E.pdf#page=22)

## Candidate and independent evidence

Annex A assigns user class 16 to the NATO JANUS reference implementation. The published reference toolkit at revision `f9f63a3831fe4feb5ac28fbbb2d2ff127f2b5415` contains a C class 16, application 0 plugin. It encodes an 8-bit station identifier, a 12-bit parameter-set identifier and a 6-bit cargo-length index in the 26-bit scheduled application-data remainder. Its length table represents 0, 1, 2, 4 and multiples of 8 through 480 bytes. The plugin and transmitter are GPL-3.0 source and are an implementation reference. A separate authoritative class-16/application-0 specification, its licensing terms, independent complete vectors and an application-specific integrity rule have not been established. The observed mapping cannot yet support a normative application-format claim. [JANUS reference toolkit](https://github.com/janus-uw/reference/tree/f9f63a3831fe4feb5ac28fbbb2d2ff127f2b5415/c/src/c/plugins)

For illustration only, the pinned toolkit transmitter appends one zero byte of encoder memory to each nonempty cargo and emits two coded symbols per input bit. At 6.25 ms per symbol this gives 32 chips or 0.2 s for one byte, 80 chips or 0.5 s for four bytes, and 7,696 chips or 48.1 s for 480 bytes. The complete awake packet adds the 176-chip, 1.1 s baseline. These figures must be checked against the selected application specification before they become implementation requirements.

Under a proposed narrow interpretation of non-excessive reservation as the shortest printed Annex B entry covering cargo duration, the reference examples select indices 43, 53 and 101 respectively. The next indices 44, 54 and 102 would exceed that model policy. Section 2.1.10 itself does not define this upper bound. The existing `JanusIntervals` implementation uses printed table entries, including the recorded index 85 discrepancy. The reference toolkit is not an independent normative oracle for resolving that discrepancy.

## Receive and timing boundary

At receiver time `r`, an awake initial-band baseline ends at `r + 1.1 s`. A one-byte reference-style cargo would end at `r + 1.3 s`. A 0.20006329 s reservation beginning at baseline end would expire at `r + 1.30006329 s`. For 0.1 s propagation and transmitter departure at 1 s, these times are 2.2 s, 2.4 s and 2.40006329 s respectively. The baseline origin is a candidate interpretation pending a source-grounded decision about reservation semantics, rather than a verified normative origin.

The current transmitter rejects non-64-bit packets and the radio delivers the packet after the whole reception. `SignalTimeInd.endTime` therefore marks whole-packet end, and `JanusMac::recordOccupancy` presently uses it as the reservation origin. A contiguous extension would make the baseline announcement available too late for a peer to protect cargo when whole-frame delivery is the only event. The current whole-packet bit-error result also cannot independently establish whether the baseline survived a cargo-only failure. A design must resolve early announcement availability and separate baseline validity from cargo validity before asserting occupancy from a failed extended frame.

## Existing duration uses

| Use in `JanusMac` | Present meaning | Required treatment |
|---|---|---|
| Initialization and contention windows | Fixed 176-chip slot and guard | Keep fixed for the initial-band access policy |
| `canTransmit` | Candidate interval currently ends one baseline after now | Use the actual validated candidate duration for cargo without changing fixed guard length |
| `recordOccupancy` repeat minimum and length | One baseline duration | Resolve against the selected repeat service and announced packet semantics |
| `recordOccupancy` reservation origin | Whole `SignalTimeInd.endTime` | Revisit with a proven baseline decoding boundary |

This investigation leaves the application specification, independent positive and negative cargo vectors, acceptable reservation interpretation, receive validity matrix and early decoding mechanism unresolved. Production cargo remains pending.

The C5 source follow-up checked the public JANUS repositories and a published explanation of the class and application fields. The public toolkit remains an implementation reference. The explanation describes the allocation framework and supplies no complete class-16/application-0 cargo vectors. The next acceptance artifact is the application profile with bit order, integrity rules and independent valid and malformed frames. [Public JANUS repositories](https://github.com/janus-uw) · [Ivor Nissen, The concept behind the user-classes inside of JANUS](https://www.researchgate.net/publication/347463702_The_concept_behind_the_user-classes_inside_of_JANUS)
