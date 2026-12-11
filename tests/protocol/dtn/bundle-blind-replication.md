# Blind replication over configured contacts

The opt-in policy removes the static next-hop filter for nonlocal bundles. Every configured outgoing peer is eligible during its window. Pacing, expiry and per-window submission and refusal markers use the same rules as static routing. The node sees configured windows and local storage. It can submit a copy even if another path has already delivered the bundle.

The source generates the golden 59 B bundle at time zero. With the common DTN epoch offset of 1000 ms, its 2000 ms lifetime gives a first expired tick at 2.001 s. Four hosts form two source-to-sink branches. All links use 1 ms propagation delay and 1 Mbit/s PPP, giving 1.752 ms one-way delay for the golden datagram.

| Case | Expected submissions | Reception outcome |
|---|---:|---|
| Diamond | Five, 295 B in total | Sensor sends at 0.2, 0.3 and 0.6 s. Relay B suppresses the repeated copy. The sink delivers the copy sent by B at 1 s and suppresses the copy sent by C at 1.3 s. |
| Reverse window | Six, 354 B in total | Relay B sends back to the original source at 0.35 s. The source suppresses this duplicate and keeps its previous submission markers. |
| Full relay store | Four, 236 B in total | Relay B has one local record for an inactive service and refuses both incoming copies. Only relay C delivers to the sink. |

The observer checks the complete wire bytes and every submission timestamp at each host. A source contact opening at 2.001 s never submits the expired bundle. The reverse window leaves the original forward contacts open, so a clear-and-restart of the source markers would be observable at 0.4 s. The destination handoff count is one in every case.
