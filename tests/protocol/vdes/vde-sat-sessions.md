# Assigned satellite data sessions

The satellite assigns an association on pair A. The endpoints latch the active board and the configured retry count. They recover the original endpoints from fragment headers and deliver one complete unsigned segment. Link ID 21 allows 73 fragment payload bytes after the 15-byte header and CRC-32. Link ID 25 allows 578 and reserves 90 slots. An application segment includes its four-byte unsigned segment header.

```mermaid
sequenceDiagram
    participant Ship
    participant Satellite
    Ship->>Satellite: #20 in RAC
    Satellite->>Ship: #12 in next ASC
    Ship->>Satellite: #30 through #32 in assigned DC
    Satellite->>Ship: #13 in next ASC, mask and optional renewal
    Satellite->>Ship: #11 in ASC
    Ship->>Satellite: #21 in RAC
    Satellite->>Ship: #12 and addressed DC fragment
    Ship->>Satellite: #29 in the mapped DSCH subchannel
```

| Fixture | Observed behavior |
|---|---|
| `M20922VdeSatAllocation` | Interferes with four advertised #12 bursts. The waiting request fails once and a fresh request uses the fifth #20 and transfers its bytes. |
| `M20922VdeSatMacAccessClass` | Classes 1 and 2 distinguish actual #20 access from actual short-data access. |
| `M20922VdeSatAscContention` | Six separate ships solicit grants. A due short ACK occupies the first ASC opportunity, five disjoint grants follow, and the final requester retries. |
| `M20922VdeSatSbbTransition` | Replaces the active bulletin while the ship holds an uplink renewal. The old request is interrupted and new access succeeds on the remapped LC. |
| `M20922VdeSatUplinkSession` | Transfers lengths spanning one and multiple allocations and recovers a lost #30 after receiving later fragments. |
| `M20922VdeSatDownlinkSession` | Recovers a lost initial grant, a lost first fragment and a lost final #29. The ship sends no ACK for an unobserved grant. A continuing grant carries a scripted repeat of the delivered fragment. The ship acknowledges both the retained history and the repeat, delivers once, and accepts fresh bytes under the same ID after expiry. |
| `M20922VdeSatBroadcast` | A four-grant sequence broadcasts a 1,900-byte segment without #29. In separate runs, one ship misses either the final fragment or its grant, and only the other ship delivers the original bytes. The sender completes at the end of the final RF burst. The incomplete receiver schedules expiry at the ASC deadline following its last decoded grant. A scripted satellite then grants the same Session ID and sends a distinct 40-byte segment, which both ships deliver once without #29. No application expiry is supplied. |
| `M20922VdeSatRetry` | In each direction, RF interference corrupts the first fragment with the advertised retry count set to zero. The sender transmits that fragment once and reports one failure. The receiver delivers nothing. The retry-enabled downlink fixture recovers from the same first-fragment loss. |
| `M20922VdeSatFinalAckTimeout` | In each direction, one complete fragment reaches the application and the sender's receiver misses the actual final ACK. With one retry configured and no continuation, the sender reports one `VDE_NO_ACK` at the mapped deadline. A new request obtains a different session ID and delivers different bytes exactly once. |
| `M20922VdeSatUplinkAckRollover` | A 15,000-byte segment advertises bin 12 and first renews seven subframes. RF occupies positions 1–176 in the lease after the initial ACK, then idles through position 200. Positions 201–210 retransmit the ten oldest unconfirmed fragments, and the receiver delivers once. |
| `M20922VdeSatVisibilityLoss` | The satellite leaves line of sight during a transfer. The sender times out, then starts a fresh transfer when the satellite returns. |
| `M20922VdeSatModes` | Independent information-block limits, fragment capacities, and symbol durations for the fixed uplink and downlink modes. |

The broadcast fixture checks all three seed-0 cases. The incomplete
receiver's ASC deadlines are 143.999673589522 s after loss of the final
fragment and 124.799673589522 s after loss of the final grant, measured
from the start of the simulation. The scripted grant and delivery check
reuse on the receiving ships.

The five selected test files passed on the `21df08015f` model with the
updated fixtures and existing debug and release libraries. From the
repository root, run the following command once with `mode=debug` and
once with `mode=release`. The broadcast trace is in
`tests/protocol/vdes/work/M20922VdeSatBroadcast/test.out`.

```sh
opp_run_protocol_tests --load . -p inet --no-build -m "$mode" \
  -w '^tests/protocol/vdes$' \
  -f 'M20922VdeSat(Broadcast|DownlinkSession|UplinkSession|Retry|FinalAckTimeout)\.test$' \
  --keep-output all
```

The final ACK timeout fixture passed both seed-0 directions in release. The uplink grant contains fewer than 200 positions, and the zero-renewal #13 is lost. The ship times out at the end of the last ASC response opportunity plus the arrival margin, at 103.199673589522 s. The addressed satellite sender times out at the final #29 transmission end plus the margin, at 95.468578351427 s. No application expiry was supplied. Each direction subsequently grants and completes one new transfer without stale fragment RF.
