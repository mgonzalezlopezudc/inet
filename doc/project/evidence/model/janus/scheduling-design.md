# JANUS sender scheduling investigation

> **Kind:** report · **Status:** partial · **Seal:** none · **Owns:** — · **Stands on:** [2017 source](../../protocol/janus/standards.md), [U1 plan](../../../../../plan/pending/u1-janus.md)

ANEP-87 Edition A Version 1 Table I defines the schedule flag, a reservation/repeat selector and an indexed duration. Section 2.2 says decoded reservation and scheduled-repeat intervals make the channel busy. Section 2.2.2 describes the 16-chip observation and 176-chip backoff slots, and permits emergency traffic at any time. Section 2.2.3 recommends at least a 176-chip shared-underwater-telephone-band guard. The source does not specify a general application queue, a sender's periodic packet creation policy or a missed-opportunity retry policy. The guard recommendation is tied to the overlapping telephone band and must not silently become a requirement in unrelated profiles. [ANEP-87 Table I and §§2.2–2.2.3](https://jedi-sec.us/downloads/MISC_PDF/ANEP-87%20EDA%20V1%20E.pdf#page=24)

The current receive-side model validates a baseline and keeps half-open local occupancy intervals. For a repeat it uses `SignalTimeInd.startTime + interval` and an occupancy duration of 176 chips. For a reservation it uses `SignalTimeInd.endTime` as the start and the indexed duration. It drops a repeat shorter than the baseline. These are existing model semantics, not an independently proven sender-service table.

## Candidate model state and events

The following table identifies the minimum decisions a baseline-repeat research service would need. It is an implementation proposal and leaves the unresolved source questions below open.

| State | Event and condition | Action and next state | Timer |
|---|---|---|---|
| No local commitment | A valid local repeat announcement is selected | Submit the announcement, record one next intended departure | None until the intended departure becomes actionable |
| Committed | Next departure arrives with a selected packet and the full candidate interval available | Run the ordinary access decision for that packet and advance the intended time once | One timer for the next intended event |
| Committed | Next departure arrives without a packet, or the declared slot has passed while unavailable | Record a missed occurrence and advance or cancel according to the selected application service | Never reschedule the same past instant |
| Any | Valid received announcement | Update receiver-local occupied interval independently of local commitments | Preserve existing observation timer |
| Any | Emergency packet becomes eligible | Follow emergency access and reconcile or cancel any overlapping local commitment | No duplicate access or commitment event |

The decision to advance after a miss, the number of future repeats, and whether access is permitted to move a departure after its announced slot are unspecified service decisions. They must be selected and tested against the application contract before implementation. A no-packet test must prove that the local schedule neither transmits an invented packet nor creates unbounded remote occupancy.

At the initial band, 176 chips are 1.1 s. If a sender departs at 1 s and announces a hypothetical 10 s start-to-start repeat, a peer 150 m away with 0.1 s propagation observes the baseline at 1.1–2.2 s and would predict the next baseline at 11.1–12.2 s under the current start-based model. A local candidate interval ending exactly at 11.1 s does not overlap that half-open interval. A candidate at 11.1 s does overlap. A candidate at 12.2 s does not overlap, subject to independently established energy and guard state. These arithmetic checks describe the candidate model rather than a verified source definition of the repeat origin.

`observationTimer` has priority 1. Radio reception completion and MAC gate delivery at ordinary priority can update received occupancy before the observation decision at the same tick. The transmitter-ended callback restores RX before synchronously acquiring a queued packet. Any commitment timer needs an explicit priority and a production-path equal-tick test against both actions. A transmitted reservation also carries the §2.1.5 wake-up recommendation, while the current model supports awake receivers only.

The reference toolkit's interval lookup can help cross-check printed table values. It does not define the missing sender commitment lifecycle for this model. No proposed sender scheduler is ready for production until its application service, time origin, missed opportunity policy and exact same-tick behavior are resolved.
