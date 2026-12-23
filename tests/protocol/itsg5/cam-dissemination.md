# Cooperative awareness

The sender's periodic checks use the simulation RNG for their initial
phase. The fixture moves the car relative to the first generated message
and checks intervals of 100 ms and 300 ms, then the return to 1 s after
three interval-triggered messages. In the queue case the 0 m sample
transmits, the 5 m sample is generated 200 ms later and held by DCC, and
the 6 m sample still triggers at the next check. The fixture observes
when the queued 5 m sample begins transmitting.

Run 2 measures time from the first generation, denoted by `t₀`. The 6 m sample differs by only 1 m from the queued CAM, but the motion check still compares against the transmitted 0 m sample. [CamDissemination.test](CamDissemination.test)

```mermaid
sequenceDiagram
    participant C as CAM service
    participant A as Access layer
    C->>A: t₀, generate CAM at 0 m
    A-->>C: Radio starts transmitting the 0 m CAM
    C->>A: t₀ + 200 ms, generate CAM at 5 m
    Note over A: DCC holds the 5 m CAM
    C->>A: t₀ + 300 ms, generate CAM at 6 m
    Note over C: Motion reference is still 0 m
    Note over A: t₀ + 310 ms, busy ratio lowered
    A-->>C: Radio starts transmitting the queued 5 m CAM
```

Run 5 holds the vehicle stationary with a 70 ms check interval. After
the first CAM, it requires two consecutive generation intervals of 1 s.
The periodic check grid alone would reach the threshold after 1,050 ms.
This tests the generation limit in ETSI TS 103 900 V2.3.1 §6.1.2.

Run 6 moves the same vehicle 5 m at 110 ms after the second CAM.
Its first motion-triggered CAM must follow at 120 ms on the original
70 ms check schedule. The intervening 1 s deadline leaves that schedule
in place.

The low-frequency container appears on the first CAM and at intervals of
at least 500 ms thereafter. A stationary case checks the second CAM and
the 10 s boundary, then triggers motion so the very-low-frequency
container can appear separately. The roadside run checks 500 ms spacing
and a nonzero ITS origin crossing the 16-bit generation-time wrap.

`asn1tools` 0.169.0 generated the roadside and vehicle reference bytes from
the pinned ETSI CAM and CDD schemas. The vehicle uses an empty path
history, upper station ID and generation-time bounds, and lower latitude
and altitude bounds. The schema constraint generator records the input
hashes. The C++ bindings implement ETSI's selected UPER containers over
INET bit streams. They require no codec library at simulation time.
The [codec experiment](vanetza/codec-experiment.md) records the Vanetza
revision, generator comparison, and roadside fixture.

The sender MAC must carry a single-hop broadcast with traffic class 2. A correct CAM payload alone cannot satisfy that condition.
