# Fixed acoustic modem service timing

The ingress filter admits exactly 256 active data bits and refuses
per-packet bitrate overrides. The fixed service transmitter carries the
unchanged 32-byte packet for one 3.9 s interval at 4 kHz analog bandwidth.
The packet-level radio passes it through at both ends. The simulation
represents the entire interval as the data part, with zero preamble and
header duration.
[Timing source and scope](../../../doc/project/evidence/model/acoustic/modem-profile-qualification.md).

```mermaid
sequenceDiagram
    participant S as Service probe
    participant F as Length filter
    participant T as Fixed-service transmitter
    participant R as Fixed-service receiver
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

The test observes each refusal at the filter and checks the packet
length and time partition on the actual transmit-start and transmit-end
signals. The previous timing composition occupied the same interval
with a 312-bit packet and a synthetic header duration. The fixed-service
path carries exactly 256 bits with a single data interval. A receiver
300 m away checks the exact arrival interval, payload length, and
error-free delivery at 11.1 s.

Both fixed-service and GenericRadio receivers listen on the same
medium in both runs. The direct GenericRadio control uses 800 bit/s and
its regular 96-bit header. It transmits all three lengths without
overrides with durations of 0.430 s, 0.440 s, and 0.450 s. The
corresponding receiver gets all three after the same 0.2 s propagation
time. Each receiver leaves the other transmitter's packets below the
upper gate. Both runs passed in debug and release. In the retained
previous release build, the same wire and interval assertions with
that build's GenericRadio receiver fail at the fixed transmission start
and pass the variable-length control.
[Protocol test](AcousticModemTiming.test).
