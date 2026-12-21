# AIS and ASM coexistence

The integrated radio ports share the vessel's mobility, UTC epoch and transmission coordinator. The coordinator grants a half-open RF interval before either MAC hands a packet to its radio. A granted interval survives a node crash until its RF end. Each receiving radio checks its local coordinator for overlap with the wanted reception.

At the same simulation time, AIS resumes reception at priority −1, before ordinary events at 0. Access timers run in ascending order with AIS at 10, ASM at 20, terrestrial VDE and satellite bulletin work at 30, and satellite service at 40. Equal priorities follow insertion order. Once a request succeeds, a higher-ranked service can report a late conflict but cannot preempt the transmission.

```mermaid
sequenceDiagram
    participant MAC
    participant Coordinator
    participant Radio
    MAC->>Coordinator: Request RF interval
    alt Interval admitted
        Coordinator-->>MAC: Grant
        MAC->>MAC: Commit announcement and access state
        MAC->>Radio: Start RF
    else Conflicting commitment
        Coordinator-->>MAC: Deny
        MAC->>MAC: Reconsider access
    end
```

| Fixture | Observed behavior |
|---|---|
| `M20922VdesAisAsmCandidateRules.test` | On a clock with a subminute UTC offset, decoded Message 4 excludes an announced timeout-zero target at both reported ranges. A distant Message 4 with no offset leaves the target free. Ordinary ITDMA occupancy and a distant Message 20 allocation are tier 4. A near Message 20 allocation excludes the slot. The next slot remains free in each case. An observer beyond receive range leaves the missed target free while a nearby observer excludes it. |
| `VdesEquipmentScheduling.test` | Synthetic requests isolate event ordering from MAC reservations. Terrestrial access precedes satellite service. A terrestrial request and a satellite bulletin request tie in either insertion order. Only the satellite-first tie produces a late conflict. |
| `M20922VdesAisAsmPriority.test` | AIS gets the contested slot whether its event enters the queue before or after the ASM timer. A queued fixed-access ASM request sends at the next disjoint slot. |
| `M20922VdesLateAisCommitment.test` | A scripted AIS frame is denied during production multi-slot ASM RF and sends after it. In a separate pair, a Message 4 finishes arriving at the scheduled MITDMA continuation boundary. The receiver decodes the announcement before the ASM timer, and only the matched report with a zero offset permits the continuation. |
| `M20922VdesAisMigrationConflict.test` | A 13-to-4 m/s speed decrease migrates autonomous Class A reservations. The control sends the retirement report at 322.186666666667 s. In the matched run a fixture-controlled three-slot ASM burst has already committed, and one conflict prevents the retirement transmission. Real AIS RF resumes and announces a migration slot with ITDMA keep. |
| `M20922VdesOwnEquipmentReception.test` | The co-site matrix exercises all sixteen local/peer service pairs under both isolation policies with a wanted arrival during local RF. The four AIS/ASM combinations also exercise arrivals already in progress. For ASM receiving ASM, the ongoing wanted arrival is on the other channel so a local transmission actually starts. |
| `M20922VdesAisAsmNoise.test` | The shared medium integrates one noise density over the 25 kHz and 16 kHz listening bands. Both RF start orders give the same listener noise measurements. |
| `M20922VdesAisAsmRestart.test` | The original crash case preserves production AIS RF. A graceful stop with an advertised ASM continuation reports one interruption. A separate crash during production ASM RF preserves its interval across restart and denies a higher-priority claimant within that interval. Both ASM cases discard the old continuation and complete a fresh request after normal startup. |
| `M20922VdesAisAdmissionState.test` | A fixture admission hook denies the first production AIS transmission. A later permitted report reaches RF. |

The migration fixture leaves AIS commitments out of the coordinator's
pre-admission query so it can reproduce a late conflict at a known reserved
slot. It uses production Class A scheduling, the real admission and conflict
path, and a real Link ID 3 RF burst. The range cases vary the position encoded
in the AIS message while keeping the RF geometry fixed. The distant observer
case checks distinct local reservation views. Collision outcomes require a
separate hidden-terminal workload.
