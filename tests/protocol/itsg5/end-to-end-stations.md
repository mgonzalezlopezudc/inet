# Integrated ITS-G5 stations

The headless protocol test places the roadside station and three road
stations at 0, 60, 120, and 180 m. A 37 m destination circle centered at
150 m includes the last two stations. The roadside application submits a
DENM at 0.500 s with one second of validity. The vehicle at 120 m also
generates CAMs. The fixture checks the configured EDCA queues and the
traffic class and TID in the outgoing frames.

| Exchange | Traffic class | EDCA queue | QoS TID |
|---|---:|---|---:|
| Vehicle CAM to the final receiver | 2 | AC_BE | 3 |
| Roadside DENM and both relay hops | 0 | AC_VO | 7 |

The diagram shows the packet route in [ItsG5EndToEnd.test](ItsG5EndToEnd.test). The vehicle and final receiver are inside the destination circle. On each DENM hop the fixture checks priority at the sending queue and on the frame itself.

```mermaid
sequenceDiagram
    participant S as Roadside unit at 0 m
    participant R as Relay at 60 m
    participant V as Vehicle at 120 m
    participant D as Receiver at 180 m
    Note over S: 500 ms, submit DENM
    S->>R: DENM unicast, TID 7
    R->>V: DENM unicast, TID 7
    V-->>D: DENM broadcast, TID 7
    Note over D: Accept DENM
    V-->>D: CAM single-hop broadcast, TID 3
    Note over D: Accept CAM
    Note over D: 1.500 s, DENM expires
```

| Test configuration | Profile at originators and relays | Format | Final receiver |
|---|---:|---|---:|
| Profile 1 | 1 | Legacy OFDM with LLC/SNAP | 1 |
| Profile 2 | 2 | NGV with EPD | 2 |
| Mixed | 2 | NON_NGV_10 with LLC/SNAP | 1 |

All three runs checked CAM and DENM content at the final receiver and
DENM expiry at 1.500 s. The mixed configuration's relay assertions use
the transmitted MAC header, LLC/SNAP EtherType, and PHY mode request.

## Live generation

From `showcases/wireless/itsg5`, run `inet --debug -u Cmdenv -c Profile1`
and repeat for `Profile2` and `Mixed`. Each 4 s run at seed set 0 recorded
16 CAM generations, 22 CAM delivery notifications, four DENM submissions,
and two DENM notifications across the four stations. All three use live
facilities generation and the global CBR path. A broadcast can count at
several receivers.

The profile 1 recorder observes `transmissionEnded` on the vehicle WLAN
and writes the IEEE 802.11 MAC representation. The vehicle computes FCS
for this capture. TShark 4.6.4 decoded frames 6, 11, and 14 as broadcasts
with DSAP and SSAP `0xaa`, LLC/SNAP EtherType `0x8947`, GeoNetworking
SHB header type `0x50`, next header 2, BTP-B port 2001, and ITS message
ID 2.

```sh
tshark -n -r - -Y 'llc.type == 0x8947 && btpb.dstport == 2001' -T fields \
  -e frame.number -e wlan.da -e llc.dsap -e llc.ssap -e llc.type \
  -e geonw.ch.htype -e geonw.ch.nh -e btpb.dstport -e its.messageId \
  < results/profile1-cam.pcapng
```

## Matched access-layer workload

The two-node `Load` configuration runs for 2.2 s. The sender offers
40 broadcast packets of 1,200 bytes at 4 ms intervals from 120 ms,
using traffic class 2. The simulator logs the packet ID, submission
time, destination, class, and byte length at the WLAN boundary. All
40 entries matched between the enabled and disabled run for each of
seed sets 0, 1, and 2. There were three pairs, with identical outcomes
within each condition.

| Local DCC | Frames transmitted | Airtime (ms) | Deferral events | Receiver peak CBR | Packets delivered | Mean delay (ms) |
|---|---:|---:|---:|---:|---:|---:|
| Enabled | 23 | 39.008 | 39 | 6.784% | 23 | 390.396 |
| Disabled | 40 | 67.840 | 0 | 33.920% | 40 | 1.696 |

Airtime sums the sender's completed radio transmissions. Peak receiver
CBR is the maximum of 22 measurements over 100 ms windows per run.
Sender CBR stayed at zero in both conditions because profile 1 counts
received energy and the traffic flows in one direction. The comparison
therefore exercises the airtime budget and minimum off-time. Mean
delivery delay is calculated per run over delivered packets.

```sh
for run in 0 1 2 3 4 5; do
  inet --debug -u Cmdenv -c Load -r "$run" \
    --cmdenv-express-mode=false --cmdenv-log-level=info > "load-$run.log"
done
for run in 0 1 2; do
  diff -u <(rg -o 'ITS-G5 offered .*' "load-$run.log") \
    <(rg -o 'ITS-G5 offered .*' "load-$((run + 3)).log")
done
opp_scavetool export -F CSV-R -f 'module =~ "**.endpoint"' \
  -o load-metrics.csv results/Load*.sca
opp_scavetool export -F CSV-R -f 'name =~ localChannelBusyRatio:vector' \
  -o load-cbr.csv results/Load*.vec
```
