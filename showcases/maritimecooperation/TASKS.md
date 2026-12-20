# Two vehicles agree on distinct task locations

> **Using a downloaded copy?** This file belongs in `showcases/maritimecooperation/`.
> Relative links and figures resolve there in the INET checkout. From the INET root,
> run `python3 tests/maritime/maritime.py cooperation --mode release --jobs 4`.
> In the printed output directory, open `cooperation/checker.log` for the
> measurements from `check_cooperation.py` on `omnetpp.ini`.

Both AUVs initially prefer task 0, but each independently computes
the same assignment after receiving the other's bid. AUV 1 reaches
task 0 at **7 s** and AUV 2 reaches task 1 at **8.403 s**.
A lost bid prevents the affected vehicle from moving until the
next successful round.

![Assigned trajectories and remaining distance after disruption](doc/task-allocation.png)

*Figure 1. A shows the measured baseline tracks. B compares AUV 2's
remaining distance after no failure, loss of a bid, and a crash
while travelling. AUV 2 remains stationary while down.*

## Two-peer exchange

At the start of each synchronized round, both peers stop at their
current positions and calculate their distances to two configured
task locations. Each sends one immutable bid containing a 32-bit
round identity, an 8-bit rank and two 64-bit distance costs in
millimetres. Neither peer requires a central coordinator.

```mermaid
sequenceDiagram
    participant A as 🤿 AUV 1 (rank 0)
    participant B as 🤿 AUV 2 (rank 1)
    Note over A,B: 1.000 s · freeze positions and costs
    A->>B: 1.000 s · bid for both tasks
    B->>A: 1.400 s · bid for both tasks
    Note over A,B: 2.000 s · exclusive decision deadline
    A->>A: Select task 0
    B->>B: Select task 1
    Note over A,B: 16.000 s · begin the next round
```

The mapping minimizes the sum of the two assigned distances. It
compares just two permutations. In the baseline, the positions
and task coordinates are in metres at a common depth of 10 m.

| Vehicle | Position | Distance to task 0 (10,0) | Distance to task 1 (10,10) |
|---|---|---:|---:|
| AUV 1 | (0,0) | 10.000 m | 14.142 m |
| AUV 2 | (0,2) | 10.198 m | 12.806 m |

The straight assignment has total distance 22.806 m, while the
swapped assignment has 24.340 m. In a tie, rank 0 takes task 0.
The costs are rounded to the nearest millimetre before comparison.
Both peers must have the same task catalogue and distinct ranks.
Duplicate, old-round and late bids cannot replace the accepted bid.

If a peer has both bids it can apply this common mapping. If it
has only its own bid it holds position. Therefore an asymmetric
loss can leave a task unassigned, while the peer that received
both bids can move to its distinct task. This protocol assumes
cooperative peers and shared round timing. It does not attempt
to recover or redistribute a failed peer's task within a round.

## Recovery in the actual simulation

| Scenario | Round 1 assignments (AUV 1, AUV 2) | Round 2 assignments |
|---|---|---|
| TaskMatched | 0, 1 | 0, 1 |
| TaskSwap | 1, 0 | 1, 0 |
| TaskTie | 0, 1 | 0, 1 |
| TaskCollision | Hold, hold | Hold, hold |
| TaskLoss | 0, hold | 0, 1 |
| TaskDeadline | Hold, 1 | — |
| TaskTick | 0, 1 | — |
| TaskCrashBeforeBid | Hold, down | 0, 1 |
| TaskCrashMoving | 0, 1 then crash | 0, 1 |

Both half-duplex radios miss their peer's bid when the two
transmissions start simultaneously. A noise burst corrupts the
first bid in TaskLoss, allowing AUV 1 to select task 0 but leaving
AUV 2 waiting. Both exchange valid bids in the next 15-second
round.

The second peer's bid starts at 1.400 s and arrives at exactly
1.568533333 s. This includes 100 ms preamble, 672 frame bits at
10 kbps and propagation over 2 m. TaskDeadline ends the decision
window at that instant and excludes the bid. TaskTick admits it
one nanosecond later.

TaskCrashBeforeBid crashes AUV 2 at 1.05 s before its bid timer
fires. It restarts at 15.5 s, aligns to the next round at 16 s
and reaches task 1 at 23.403 s. TaskCrashMoving crashes it at
4 s during the first leg. Its position freezes until the round
2 decision at 17 s, then it completes the remaining leg at
21.403 s. The scenario sets the acoustic radio's initial mode
to receiver so a restarted radio can receive its peer's first
bid before sending its own.

## Model scope

The [waypoint mobility](../../src/inet/mobility/single/CooperativeWaypointMobility.cc)
integrates straight legs at up to 2 m/s, stops at their endpoint,
and handles a new command by freezing the current position before
recalculating a leg. It uses no acceleration, drag, current or battery
model. Fixed scheduling and travel costs make the assignment
deterministic. A larger fleet needs an explicit protocol for
membership, partial assignment, task completion and conflict resolution.

The [checker](check_cooperation.py) compares task selections,
actual bid departure times, accepted rounds and an independent
trajectory integration at each 50 ms sample. It also checks
arrival events and ensures the two decisions in each round never
duplicate a task. See the [reproduction commands](README.md#reproduce-the-results).
