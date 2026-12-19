# FlexRay cycle sensitivity

The gateway can repeat slot 3 every 2.5, 5 or 10 ms with the same CAN
traffic, Ethernet link, FlexRay bit rate, payload size and slot duration.
All three single-channel schedules reached active operation in a 240 ms
run. The slower cycle also delayed startup. For a comparison of steady
operation, release commands after the last peer has joined the cluster.

## Step 1. Fit each cycle to the supported schedule

The [cluster parser](../../../src/inet/linklayer/flexray/FlexRayClusterConfiguration.cc)
requires 1 µs macroticks, the shared time units for scheduling. It accepts
8–16,000 macroticks per cycle, 2–1,023 static slots, 0–7,988 minislots
and 1–805 macroticks of network idle time. These individual limits do
not guarantee a valid combination. The four segment lengths must sum
exactly to the cycle duration. The controller also needs enough idle time
for clock correction.

```mermaid
flowchart LR
    S["Static segment<br/>N × 35 µs<br/>slots 1, 2 and 3 in use"] --> D["Dynamic segment<br/>M × 9 µs<br/>no traffic"]
    D --> W["Symbol window<br/>40 µs"]
    W --> I["Network idle time<br/>14 µs"]
    I -->|Next cycle| S
```

**Figure 1.** Cycle geometry in all three schedules. The numerical values
come from the model defaults. Only the numbers of static slots and minislots
and the matching cycle length change. The two added schedules are
experimental choices for this example.

| Configuration | XML schedule | Static slots N | Minislots M | Segment sum in µs |
|---|---|---:|---:|---|
| Cycle2500 | [cycle2500.xml](cycle2500.xml) | 38 | 124 | 1,330 + 1,116 + 40 + 14 = 2,500 |
| General | [schedule.xml](schedule.xml) | 85 | 219 | 2,975 + 1,971 + 40 + 14 = 5,000 |
| Cycle10000 | [cycle10000.xml](cycle10000.xml) | 170 | 444 | 5,950 + 3,996 + 40 + 14 = 10,000 |

Changing only `gMacroPerCycle` would leave 5,000 µs of configured segments
and fail validation. For the shorter cycle, the default static segment alone
would exceed the entire budget. These schedules change only unused slots
after the three assigned slots. They retain the 4 µs action point offset,
the eight-word static payload and all node delay corrections. With additional
transmitters, check slot availability again before reusing them.

## Step 2. Check startup and repeated reception

From the gateway directory, with the debug INET library built and the
OMNeT++ and INET environments active, run

```sh
python3 check_routing.py --debug --cycles
```

The check launches run 0 of each configuration from [routing.ini](routing.ini)
in a temporary result directory. It requires each controller to enter and
stay in `NORMAL_ACTIVE`, verifies every observed interval between successive
slot 3 receptions at both peers, and checks delivery of all ten Ethernet
payloads. For a separate run with retained vectors, use
`inet --debug -u Cmdenv -f routing.ini -c Cycle2500 -r 0`.

The following observations use seed 0, the same wakeup commands and the
same ten CAN frames sent every 10 ms from 50 ms through 140 ms.

| Cycle | Gateway active (ms) | Peer 0 active (ms) | Peer 1 active (ms) | First slot 3 at peer 1 (ms) | Slot 3 count at peers 0 / 1 |
|---|---:|---:|---:|---:|---:|
| 2.5 ms | 37.041050 | 39.541050 | 42.041075 | 52.146075 | 76 / 76 |
| 5 ms | 52.041050 | 57.041050 | 62.041075 | 62.146075 | 37 / 36 |
| 10 ms | 82.041050 | 92.041050 | 102.041075 | 102.146075 | 15 / 14 |

The 2.5 ms cluster was ready before the first CAN update. With longer
cycles, updates began during startup. The gateway writes the most recent
value to a continuous transmit buffer. A later write can replace an update
before the peer is ready, and later cycles can repeat one value. A slot count
therefore cannot tell how many distinct CAN updates a peer consumed.

## Step 3. Account for the sender phase

```text
Peer 1 slot 3 observations after all controllers are active
Time (ms)   112.146075   114.646075   117.146075   119.646075   122.146075
2.5 ms          ●────────────●────────────●────────────●────────────●
5.0 ms          ●─────────────────────────●─────────────────────────●
 10 ms          ●───────────────────────────────────────────────────●
```

**Figure 2.** Measured reception instants in a 10 ms window. All three
cycles align at the endpoints. A frame admitted at 110.218 ms has the same
next slot observation at 112.146075 ms in all three runs. The intervening
opportunities matter when the input arrives later. For example, a write
at 113 ms would have a different next opportunity for each cycle.

For the integrated single-channel domain example, select
`*.onboard.configuration.schedule = xmldoc("../gateway/cycle2500.xml")`
or `xmldoc("../gateway/cycle10000.xml")` from the platform directory.
Vary command phase relative to the cycle or report it alongside delay.
The numerical startup times above apply to this gateway topology and its
clock settings. A vehicle-level comparison should check the actual command
bytes and actuator time in each run.
