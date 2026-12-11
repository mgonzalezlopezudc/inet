# Acoustic flooding verification

`Flooding.test` uses production `UnderwaterFlooding` on four hosts sharing one acoustic medium. Hosts are 100 m apart in a line. Each sends through a real UDP socket and the default no-ACK acoustic interface. The observer copies the packet bytes in the app signal callback.

| Control | Source submissions | Relay submissions | Unique receiving hosts |
|---|---:|---:|---:|
| Budget 0, 5 B payload | 1 | 0 | 1 |
| Budget 1, 5 B payload | 1 | 1 | 2 |
| Budget 2, 5 B payload | 1 | 2 | 3 |
| Budget 2, 10 B payload | 1 | 2 | 3 |
| Budget 2, 100 ms maximum age | 1 | 0 | 0 |
| Diamond with budget 1 | 1 | 2 | 3 |

The source starts with sequence zero and generates at 1 s. The receive-first timer forwards a fresh broadcast after UDP admission. With a 5 B payload the independent one-hop delay is 116,666,667 ns in the line. The age control expires before the first neighbor can complete reception. The 10 B payload exactly consumes a 68 B IPv4 MTU. A manual control with an 11 B payload fails the source's MTU check before any send. The observer checks the transmit interface and DF requests and the receive tags and header fields. The line uses no jitter draws. The diamond uses two draws to separate relay departures and the terminal sink records one delivery despite both relay submissions.

`FloodingQueue.test` keeps one pending slot and uses a dedicated MT RNG seeded at 1. Its first two bounded draws are 1,791,095,845 ns and 2,135,392,491 ns. The run with a wrong algorithm, pending duplicate and pending-full refusal reproduces the same accepted-record sequence and timing as the clean run. The same-tick expiry run replaces an expired pending record and later submits only the replacement. The node shutdown cancels its pending attempt and the restarted relay accepts a fresh record. This control configures the radio's `initialRadioMode` as `receiver` for `Radio::handleStartOperation`. With history capacity one, forwarding X, Y, a duplicate Y and X again produces transmissions for X, Y and X.

The [C0 evidence](../../../doc/project/evidence/model/acoustic/underwater-routing-design.md) records the adjacent-link qualification, unicast and wrong-interface controls. The protocol is a local UDP overlay with a private header. Successful submission counts local socket handoff.
