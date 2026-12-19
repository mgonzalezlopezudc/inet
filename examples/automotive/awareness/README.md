# Pedestrian, roadside sensor and stopped traffic reports

This example tests two independent ways to learn about a pedestrian. Their
station broadcasts its own position and velocity. A roadside station also
detects the pedestrian once they enter its 10 m sensor radius. The roadside
station separately listens for vehicle Cooperative Awareness Messages (CAMs)
and uses the existing DENM service to warn nearby drivers of observed stops.

```mermaid
flowchart LR
    P["Pedestrian mobility<br/>1.5 m/s"] --> V["Pedestrian station<br/>VAM every 500 ms"]
    P -. "Ideal sensing within 10 m" .-> S["Roadside station<br/>CPM every 500 ms"]
    C["Vehicle mobility"] -. "Ideal sensing within 10 m" .-> S
    C --> A["Vehicle station<br/>CAM"]
    A -->|"ITS-G5 radio"| D["Roadside detector<br/>Low speed for 3 s"]
    D -->|"Stop or group qualifies"| H["Stationary vehicle<br/>DENM"]
    V -->|"Single hop"| R["Receiver<br/>Reported position, speed and age"]
    S -->|"Single hop"| R
    H -->|"GeoBroadcast"| R
```

Dashed arrows show direct mobility samples available to the simulated sensor.
The three paths to the receiver use ITS-G5. The sensor has no access to the
pedestrian's transmitted messages when making its own observations.

Enable the ITS-G5 feature, build INET, load the OMNeT++ and INET environments
and run from this directory. The automated checks use a temporary results
directory. Omit `--debug` for a release build.

```sh
inet --debug -u Cmdenv -c Stopped -r 0
python3 check.py --debug
```

Each configuration runs for 6 s with seed set 0. The pedestrian starts at
x = 25 m, walks at 1.5 m/s and transmits every 500 ms from 100 ms. The
roadside station at x = 40 m samples every 500 ms from 300 ms. Its first
pedestrian observation is at 3.8 s. The parked vehicle at x = 45 m is in
range for the whole run. The table counts objects across all received
reports, so a report containing two objects contributes two observations.

| Configuration | Changed condition | Pedestrian reports | Roadside reports | Object observations | Warnings |
|---|---|---:|---:|---:|---:|
| Stopped | One stationary vehicle sends CAMs | 12 | 12 | 17 | 1 |
| Moving | The vehicle travels at 5 m/s | 12 | 12 | 7 | 0 |
| NoContinuity | A 400 ms CAM timeout and 1 m sensor radius | 12 | 12 | 0 | 0 |
| Queue | Two stationary CAM senders 10 m apart, 15 m grouping radius | 12 | 12 | 17 | 2 |
| Separate | The same senders, 5 m grouping radius | 12 | 12 | 17 | 0 |

These are deterministic checks of this short link. The ideal sensor samples
the configured mobility modules directly, without occlusion or noise. Vehicle
and pedestrian radio traffic still crosses BTP-B, single-hop GeoNetworking
and ITS-G5. The pedestrian uses linear mobility and the existing station
router, with CAM generation off. The experimental service does not change
the router's station type. Sensor targets are configured at initialization.
Deleted targets are skipped. New arrivals require a new configuration.

## What triggers a warning

The detector requires CAMs at or below 0.5 m/s spanning at least 3 s, with
no observed gap above 2 s by default. It counts distinct station IDs with
fresh, sustained stops near the current report. The optional group threshold
is a queue heuristic. It cannot distinguish lanes, traffic lights or parked
vehicles. Each qualifying station can cause one warning per validity interval.
The trace uses the preceding observed location, with height change unavailable.
The stationary vehicle subcause is unavailable because speed cannot establish
why a vehicle stopped. Warnings lapse after 30 s by default. Motion resets the
observation interval and does not send an early cancellation.

## Experimental application bytes

The vulnerable road user awareness (VAM) and collective perception (CPM)
applications use a private INET format. They do not implement ETSI VAM or CPM
ASN.1, generation rules or on-air interoperability. The CAM and DENM services
retain their existing encoding. In this example the private BTP-B destination
ports are 60001 for VAM and 60002 for CPM. Both use a one-second packet
lifetime. Each integer is big-endian.

| Field | Bytes | Meaning |
|---|---:|---|
| Version and kind | 1 + 1 | Version 1, kind 1 for VAM or 2 for CPM |
| Sender | 4 | Configured station ID |
| Sample time | 8 | Elapsed simulation milliseconds, truncated |
| Count | 1 | VAM carries one object. CPM carries 0 through 48 |
| Object ID | 4 | VAM sender ID or one-based index in the sensor's target list |
| x, y, vx, vy | 4 each | Scene position in cm and velocity in cm/s, rounded then biased by 2³¹ |

Repeat the last two rows once per object. A receiver records packet age and
the number of objects per report, followed by one ID, position and horizontal
speed sample per object in message order. The receiver only learns the reported
state over the radio. An application comparing reports must account for the
sender-local object IDs.
