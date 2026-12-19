# Delivery reports across two contacts

[Recovering stored bundles after a restart](RESTART.md) covers shutdown,
crash, delayed service registration, expiry and duplicate suppression.

The source bundle agent can request delivery reports and retire a stored
whole bundle when a matching report from its destination arrives. The
option is `retireDeliveredBundles`. It defaults to false and requires
`enableDeliveryReports`. The destination must also enable delivery reports.
The report is an administrative bundle. It needs a reverse route and a
reverse contact.

```mermaid
sequenceDiagram
    participant G as Ground relay
    participant S as Shore
    G->>S: Observation during 80–90 s contact
    S->>G: Delivery report during 85–95 s reverse contact
    Note over G: Release matching stored bundle and keep duplicate history
    G->>S: Only records without reports during 110–160 s contact
```

Run from this directory after building INET and sourcing the OMNeT++ and
INET environments.

```sh
python3 check.py /tmp/delivery-feedback
```

The checker runs a baseline, timely feedback, a missing reverse contact,
feedback delayed until the second contact and a short reverse contact that
returns only two reports. It measures data and report submissions separately
and checks shore deliveries. An invalid configuration must fail at startup.

| Case | Data submissions | Report submissions | Unique at shore | Data duplicates |
|---|---:|---:|---:|---:|
| Baseline | 11 | 0 | 6 | 5 |
| Timely feedback | 6 | 5 | 6 | 0 |
| Missing reverse contact | 11 | 0 | 6 | 5 |
| Late feedback | 11 | 6 | 6 | 5 |
| Short reverse contact | 9 | 2 | 6 | 3 |

These are deterministic seed 0 results in release and debug builds. Five
early observations are delivered before the satellite observation arrives.
Reports consume contact capacity. The simulation assumes
that a report bearing the destination node identity is trustworthy. It
does not authenticate reports. It does not retire fragments or bundles
originated at another node. Enabling retirement requests a delivery report
for every local bundle. An outgoing request that would require source
fragmentation is refused as unsupported, because this report path handles
whole bundles.

## Return confirmation to the observation origin

`SourceFeedback` adds explicit service channels from the ground relay to
the buoy and separate sensor and AUV feedback endpoints. A matching report
emits the original observation bytes from the bundle agent. Each feedback
endpoint checks the record format, intended source identity, age and
duplicate history. The channels have fixed propagation delays of 1 ms to the buoy,
1 ms from the buoy to the sensor and 200 ms to the AUV. They represent
connected services and do not simulate radio contention or radio energy.
The sensor and vehicle feedback endpoints are separate modules. They do
not yet change their observation sources' behavior.

With the early reverse contact, the buoy receives five confirmations.
Two reach the sensor endpoint and three reach the AUV endpoint. A one-second
feedback age limit rejects all five at the ground relay. Closing the reverse
contact yields no confirmations. These three configurations pass in both
build modes. The separate `MarineDeliveryFeedback.test` injects a duplicate,
the wrong source ID and an expired observation at an endpoint.

The separate `MarineDeliveryFeedbackOrder.test` delivers a bundle and
returns its report over UDP. Its listener calls the agent's forwarding
query from inside the delivery callback and checks that the original
payload is intact and the forwarding record has already been removed.
