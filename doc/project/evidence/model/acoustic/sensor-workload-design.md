# Observation workload and forwarding qualification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U15](../../../../../plan/pending/u15-marine-sensor-applications.md)

The numeric workload, freshness analyzer and batching fixtures are exercised through the existing observation source and sink. The comparison records sample generation, network record generation, actual receipt and age as distinct events. [Wired protocol evidence](../../../../../tests/protocol/maritime/numeric-observation.md) · [Acoustic comparison](../../../../../examples/maritimegateway/README.md).

## Deadline policy investigation

This hand trace isolates the effect of queue ordering. Two distinct 18 B readings fit a queue of two records. With a 5 s age limit, the newer record is generated at 5 s and enters first at 5.1 s. The older record was generated at 1.5 s and enters next at 5.2 s. Service is available from 6 s with 2 s pacing and 0.25 s delivery delay. Expiry is exclusive at 6.5 s and 10 s for the older and newer records respectively.

| Policy | First submission and delivery | Next disposition |
|---|---|---|
| Current FIFO | Newer at 6 s, delivered at 6.25 s | Older expires at 6.5 s |
| Candidate earliest deadline | Older at 6 s, delivered at 6.25 s | Newer submits at 8 s and arrives at 8.25 s |

With one queue slot the older record is refused when it arrives, so neither policy improves its outcome. With both records expiring at 6 s the expiry sweep removes both before transmission. Equal deadlines should preserve FIFO order in a future comparison. Earliest-deadline selection has no unconditional starvation guarantee under sustained overload. A separate proposal must state the offered-load bound or specify and test a service rule for waiting records. The existing gateway remains the FIFO control.

## Bulk records

The observation header carries the length of one complete record. The selected no-fragmentation UDP path and VDE service cap bound that record. Carrying larger logical objects would require a separately defined service. Its qualification must cover segment identity, maximum retained bytes, timeout, duplicate or conflicting segments, and end-to-end completion before a new wire format is proposed.
