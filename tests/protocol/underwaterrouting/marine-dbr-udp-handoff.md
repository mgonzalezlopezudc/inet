# DBR delivery through a UDP-only gateway

[MarineDbrUdpHandoff.test](MarineDbrUdpHandoff.test) exercises the base observation gateway on a buoy. Enable MaritimeDbrHandoff and loopback support. For an isolation check, disable MaritimeDtnGateway, MaritimeDtnSink, BundleProtocolResearch, MaritimeVdeGateway, Vdes and Ais. The [integrated control](marine-dbr-observation-handoff.md) needs MaritimeDtnGateway and separately checks bundle admission.

```mermaid
sequenceDiagram
    participant S as Source at 120 m
    participant B as DBR sink at 90 m
    participant A as Adapter
    participant G as UDP gateway
    participant R as Local receiver
    S->>B: Acoustic broadcast created at 1 s
    B->>A: Unique observation
    A->>G: Loopback UDP to port 2000
    Note over G: Service opens at 2 s
    alt Lifetime 1 s
        G->>G: Expire queued record
    else Lifetime 2 s
        G->>R: Loopback UDP to port 3000
    end
```

Both runs require one handoff and one gateway admission. The first requires one expiry, no submission and no unique delivery. Replacing the creation timestamp at the adapter would incorrectly extend the lifetime past the opening instant. The second requires one submission and one unique five-byte payload. Loopback isolates queue service from any surface link. This fixture establishes neither long-range delivery nor bundle admission.
