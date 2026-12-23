# MAPEM and SPATEM at a native SUMO intersection

| SUMO movement | Link index | MAPEM lane pair | SPATEM signal group |
| --- | ---: | --- | ---: |
| West to east | 1 | 1 to 3 | 2 |
| South to east | 0 | 2 to 3 | 1 |

```mermaid
sequenceDiagram
    participant S as SUMO controller
    participant R as Roadside station
    participant V as Receiving vehicle
    S->>R: Committed phase and next switch
    R->>V: MAPEM lane topology
    R->>V: SPATEM phases for both groups
    Note over V: Match intersection, geometry revision and lane connection
    Note over V: Expire the observation 300 ms after publication
```

`SumoItsG5Intersection.test` checks both vehicles over a full program period and compares the received phase and bound with the actual light state at publication. A second run delays the map, delivers a mismatched revision, then supplies a matching map. The publisher sends an older SPATEM before the original expiry; the observed state must be valid after the matching map, must never report the older publication time, and must expire at the original deadline. Each vehicle must receive all three submitted payloads in order. The test compares their publication times with 300, 250 and 720 ms from the UTC origin. The movement age must still refer to the first message until expiry and to the fresh message after recovery. The parent provides the facilities services and native timing separately. This fixture verifies their composition in the unsigned, direct broadcast scenario.

A third run gives the green phase 3,700 s. The fixture compares the reported phase with the committed SUMO state while checking that the receiver reports no finite timing bound for the switch beyond the wire horizon. The prior implementation reported a switch one hour early.

The fourth run enables speed advice on a longer red. The test observes
the west vehicle below 4 m/s in the actual 2 s SUMO snapshot, checks that
the controller subsequently withdraws the cap, and verifies that the
south vehicle receives no cap. A fifth run supplies a finite red bound
in a scripted broadcast. It verifies withdrawal at the exact observation
expiry of 600 ms even though the advertised red bound extends to 10 s.

The [paired comparison](check-intersections.py) follows both cars through
arrival. It also checks a two-junction corridor with an ambulance and two
crossing vehicles. Both signals have to reach main-road green early while
preserving twenty consecutive 100 ms yellow samples immediately before green. An unmatched station ID must
leave the trip results identical to fixed-time operation. The
[showcase](../../../showcases/wireless/itsg5/sumo/README.md#speed-advice)
describes the controls and reproduction command.
