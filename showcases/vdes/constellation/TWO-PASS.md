# One vessel, two passes, two deliveries

The same vessel can send a salinity reading through each satellite. With both
ground contacts open, shore receives two distinct records. Remove the second
contact and both satellite transfers still succeed, but shore receives only
the first record by the end of the 240 s run.

## Follow the records

Source 42 generates readings at 64 s and 184 s. The vessel gateway uses the
allocated VDE-SAT service through `ship[0]` (MMSI 244001001). Each satellite
checks the vessel, destination and observation age before forwarding the
record over a 2 s modeled feed. The ground station then sends it over UDP to a
shared Bundle Protocol version 7 (BPv7) relay, where it waits for a contact.

```mermaid
sequenceDiagram
    participant V as Vessel
    participant A as Satellite 1
    participant B as Satellite 2
    participant R as Ground relay
    participant S as Shore
    V->>A: Record 1 generated at 64 s
    A->>R: Validated record via first ground feed
    R->>S: Contact opens at 110 s
    Note over V,B: First pass ends at 120 s. Vessel acquires satellite 2 at 182.392 s.
    V->>B: Record 2 generated at 184 s
    B->>R: Validated record via second ground feed
    alt Second contact opens at 230 s
        R->>S: Deliver record 2
    else Second contact omitted
        Note over R: Record 2 remains buffered at 240 s
    end
```

The bulletin windows begin at 60 s and 180 s. In the seed 0 run, the
`activeSatelliteId` vector shows acquisition at 62.392 s and 182.392 s,
respectively, with no active satellite between the two passes. The
`satelliteHandovers:last` scalar counts **two acquisitions**, including the
first one. This example tests a change of serving satellite across a gap.
It does not move an in-flight segment from one satellite to another.

## Reproduce the comparison

With the INET release library built and the OMNeT++ and INET environments
active, run from `showcases/vdes/constellation`.

```sh
inet --release -u Cmdenv -c ConstellationTwoPassDelivery -r 0
inet --release -u Cmdenv -c ConstellationTwoPassMissedContact -r 0
python3 -m unittest -v test_constellation
```

The control removes only the second ground contact. Recorded results for run
0, seed 0, with times in simulation seconds, are shown below.

| Measurement | Both contacts | First contact only |
|---|---:|---:|
| Ground contacts | [110, 160), [230, 240) | [110, 160) |
| Successful allocated uplinks | 2 | 2 |
| Ground handoffs from satellite 1 / satellite 2 | 1 / 1 | 1 / 1 |
| BPv7 admissions | 2 | 2 |
| Ground relay UDP submissions | 2 | 1 |
| Unique records at shore | 2 | 1 |
| Shore arrival times (s) | 110.001012, 230.001012 | 110.001012 |

Use the shore sink's `unique` count and `observationDelay` vector to determine
delivery. Subtracting the measured delay of 46.001012 s from either arrival
recovers the generation time. The relay retains a copy after submitting a
bundle over UDP. The first copy expires around 214 s in both runs, so the relay's
`expired` count alone cannot identify a missed delivery.

These are scripted pass and contact times. The independent
[orbit generator](ORBIT-GENERATOR.md) supplies other schedules. This pair of
configurations leaves the original single-observation scenario and its
derived observatory network on their existing ground paths.
