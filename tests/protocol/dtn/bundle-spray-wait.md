# Spray-and-Wait credits over UDP

[BundleSprayWait.test](BundleSprayWait.test) sends a bundle from a sensor
through a relay to a receiver. The sensor offers half its credits to the
relay, rounded down. The relay offers one credit to the final destination.
The fixture runs for 5 s with nanosecond ticks and injects faults at the UDP
socket gates.

| Case | Stimulus | Expected result |
|---|---|---|
| 0 | Start with four credits | The sensor debits two, the relay grants two and the receiver delivers once. |
| 1 | Drop the first offer | The sensor submits twice and debits two credits in total. |
| 2–3 | Drop the relay's first acceptance or delay the first offer | The relay recognizes the replay and grants only two credits in total. |
| 4 | Repeat an offer with a different credit count | The relay refuses the conflict and retains the original grant. |
| 5–6 | Limit relay storage to one byte or delay ingress until expiry | The relay refuses the offer and the receiver delivers nothing. |
| 7 | Drop the receiver's first acceptance | The receiver grants one credit, recognizes the replay and delivers once. |
| 8 | Configure 65,535 credits on all three nodes | The sensor debits 32,767 credits, the relay grants 32,767 and the receiver delivers once. |

Cases 9–14 deliberately fail during initialization. The runner must report
nine successes and six errors in the same batch.

| Case | Sensor configuration | Expected rejection |
|---|---|---|
| 9–10 | −1 or 65,536 credits | The agent rejects the count before converting it to 16 bits. |
| 11 | Four credits with persistent storage | The agent cannot restore volatile credits. |
| 12 | Four credits with blind replication | The UDP adapter requires dedicated Spray-and-Wait bindings. |
| 13 | Zero credits with blind replication and Hop Count forwarding | The agent requires static routes for Hop Count forwarding. |
| 14 | Four credits with an empty `udpClaModule` on the agent | The adapter requires the agent to point back to it before starting credit transfers. |

Case 13 isolates the initialization order. Zero disables Spray-and-Wait,
so only blind replication conflicts with Hop Count forwarding. The agent
must see the configured value before the adapter starts and loads its
runtime settings. The [blind replication fixture](bundle-blind-replication.md)
checks successful forwarding with that policy.
