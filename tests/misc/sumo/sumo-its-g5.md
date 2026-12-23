# ITS-G5 station lifecycle on a native SUMO road

`SumoItsG5.test` uses the real TraCI process and the showcase road with three vehicles. The observer sees CAM generation from a newly created station, matches the position and heading to the committed SUMO snapshot, and checks delivery of BTP-B 2001 over SHB. It triggers and cancels one BTP-B 2002 DENM and checks that only the vehicle inside the GeoBroadcast circle receives either message.

The inside and outside vehicles must each generate CAMs. Each distinct payload must leave its own MAC once with a single-hop header. The generation timestamp follows publication in this model. For example, the first inside CAM uses the 1.0 s position snapshot at about 1.060 s. This check distinguishes the two instants and leaves conformance of the position determination timestamp open. Both roadside DENM frames must also reach the outside MAC while the vehicle is beyond 35 m. The test compares the MAC bytes through the payload and excludes the uncomputed frame check sequence.

```mermaid
sequenceDiagram
    participant S as SUMO
    participant N as INET node manager
    participant V as Vehicle station
    participant R as Roadside station
    S->>N: Completed departure step
    N->>V: Create and initialize ITS-G5 station
    V->>R: CAM over SHB and BTP-B
    R->>V: Circular DENM followed by cancellation
    S->>N: Third vehicle arrives
    Note over N: Delete its station, including the pending CAM timer
```

The probe checks a CAM exchange between surviving stations after the third station disappears. The native `SumoDynamicHost.test` exercises in-flight radio lifetime independently. The parent supports live SUMO stations with UDP but lacks this ITS-G5 composition.

The probe saves each vehicle's coordinate and sample time when SUMO signals step completion. Each CAM must carry that coordinate and a generation timestamp distinct from the sample timestamp. These checks also execute in release mode. ETSI TS 103 900 V2.3.1 §6.1.4.2 ties the vehicle timestamp to position determination. This fixture observes the last SUMO update and the time of the current read. It does not establish which instant a real positioning system would report as the determination time.
