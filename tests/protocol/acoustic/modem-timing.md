# Fixed acoustic modem service timing

The configured service sends a single 32-byte unit in 3.9 s over a
generic acoustic radio. The ingress filter admits exactly 256 active
data bits and refuses per-packet bitrate overrides. The simulator
allocates 56 additional bits to its generic PHY header and uses
80 bit/s for both parts, yielding `(256 + 56) / 80 = 3.9 s`.
The 56-bit allocation is a simulation choice. The documented timing
reference gives aggregate duration and nominal bandwidth.
[Timing source and scope](../../../doc/project/evidence/model/acoustic/modem-profile-qualification.md).

```mermaid
sequenceDiagram
    participant S as Service probe
    participant F as Length filter
    participant T as Generic radio
    participant R as Receiving radio
    S->>F: 31 B at 1 s
    Note over F: Refused
    S->>F: 32 B at 7 s
    F->>T: Admit service unit
    T->>R: Transmit 7.0 to 10.9 s
    Note over R: Arrive 7.2 to 11.1 s
    S->>F: 33 B at 13 s
    S->>F: 32 B with a bitrate override at 19 s
    Note over F: Both refused
```

The test observes each refusal at the filter and checks the real
radio's transmit-start and transmit-end signals. A receiver 300 m away
checks the exact arrival interval, payload length, and error-free
delivery at 11.1 s. The direct GenericRadio control uses 800 bit/s and
its regular 96-bit header. It transmits all three lengths without overrides
with durations of 0.430 s, 0.440 s, and 0.450 s. The receiver gets
all three after the same 0.2 s propagation time.
[Protocol test](AcousticModemTiming.test).
