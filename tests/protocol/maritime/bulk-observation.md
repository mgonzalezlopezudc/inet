# Bulk observation through the UDP gateway

`MarineBulkObservationSource` emits one configured `objectPayload` under
one `objectId`, starting at `startTime` and pacing segments with
`sendInterval`. It stamps every segment with the object's first emission
time and a distinct ordinary observation sequence. The gateway forwards
the opaque records using its existing queue and socket. Point the gateway
at a dedicated `MarineBulkObservationSink` port and set `maximumAge` to the
object's maximum age. The sink signals `objectReceived` with the complete
bytes once it verifies the object CRC.

The network-order segment prefix and capacity rules are defined in the
[bulk contract](../../../doc/project/evidence/model/acoustic/sensor-workload-design.md#bulk-records).
The sink reserves the declared object length and one replay identity when
it admits the first segment. Completion, conflict and checksum failure drop
the assembly bytes and keep its identity to the original deadline. Exact
duplicates neither extend the deadline nor consume another reservation.
Each sink holds at most four assemblies, 262,144 reserved payload bytes
and 16 active or terminal identities. A stop cancels the expiry timer.
On restart of the same instance, the sink retains the original timestamps
and clears expired state before admitting more data.

```mermaid
flowchart LR
    S[Bulk observation source] -->|Paced v1 UDP segment records| G[Observation gateway]
    G -->|Original segment records| R[Bulk observation sink]
    R -->|Verified complete object| O[objectReceived]
```

`MarineBulkObservation.test` uses real IPv4 UDP over two Ethernet
networks, with independent addressed hops joined by the production
observation gateway. The source control checks a 171-byte object in
two segments. Independent wire inputs exercise reverse order, a repeat,
contradictory bytes, CRC failure, expiry in transit, a fifth concurrent
object, and a malformed segment. A boundary run reconstructs 65,536
bytes from 386 segments. The observer checks exact object bytes and the
scalar expectations check closure and capacity outcomes separately.

The parent lacks both bulk application types. Use the existing
observation batch and gateway protocol fixtures as controls on their
ordinary UDP paths.

All eight bulk cases passed in both native debug and release under
`opp_test`. The two builds and test logs are under
`/tmp/inet-native-maritime-adapters.pPnDM2`.

## Same-instance restart

The lifecycle cases use the same production UDP path and stop only the
shore application's instance. Both objects use a creation time of 1 s
and an expiry of 4 s.

| Case | Stimulus | Observation |
|---|---|---|
| Restart before expiry | The first segment arrives before shutdown at 1.5 s. The gateway submits the second segment during downtime, then again at 3 s after startup at 2.5 s. The app stops and starts again at 3.1 and 3.2 s, then both segments replay before the original expiry. A further segment departs at 4.25 s. | One byte-identical object completes between 3 and 3.1 s, confirming the segment sent during downtime did not complete it. The second restart preserves its completion identity for the two duplicate segments. The sink rejects the late segment as expired, and zero bytes remain reserved. |
| Restart after expiry | One segment arrives before shutdown at 1.5 s. The app starts again at 4.25 s with no subsequent arrivals. | Startup releases the expired partial assembly. The sink records one expired object, zero expired segments, zero completions, and zero reserved bytes. |

These controls pass along with the original eight cases in debug and
release using `opp_test` in
`/opt/workspace-opt/inet-u15-bulk-lifecycle.L6FHLB`. They exercise the
existing sink behavior. In a separate debug run, omitting the restart
script makes the first case fail its completion-time assertion at
2.00001642 s, when the segment intended for downtime completes the object.

The [bulk observatory showcase](../../../showcases/maritimegatewayvde/README.md#bulk-observatory)
also runs the production endpoints across acoustic UDP, acknowledged TER
and wired UDP to shore. Both segments completed TER service and reached
the shore bridge in each of the three seed-zero debug and release
configurations. The ordinary run reconstructed a single 320 B object.
The 12 s shore deadline control expired one partial assembly and one late
segment. The unbound-port control recorded zero shore reassembly events.
