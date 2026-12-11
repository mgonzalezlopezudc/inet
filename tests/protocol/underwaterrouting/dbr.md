# Depth-based forwarding verification

DBR uses the same UDP port, private header and receive path as flooding. It sets algorithm byte 1 and computes progress from the advertised last-hop depth minus the local configured depth. The implementation uses bounded pending and forwarding history. It follows the pending-queue and holding-time concepts in [Yan, Shi and Cui (2008), §3.3](https://dl.ifip.org/db/conf/networking/networking2008/YanSC08.pdf).

For this profile, only strictly positive progress can create a forward. A compatible shallower or equal-depth copy can cancel a pending forward, even with zero hop budget. A positive-budget copy with better timing can advance the pending timer. The pending copy supplies the original hop budget, creation time and payload. The relay decrements that budget and inserts its local depth on submission. Lifetime expiry and bounded FIFO history are local profile choices.

## Radio timing

`Dbr.test` uses source depth 120 m and relay depths 60 and 90 m in a single acoustic medium. With R=150 m, delta=30 m and speed 1500 m/s the two holds are 0.6 and 0.8 s. The source starts at 1 s. The transmit timing comes from the medium's signal insertion events. The observer separately sees the app submissions.

| Airtime | Source reception complete at early relay | Source reception complete at later relay | Early relay transmits | Later relay transmits |
|---|---:|---:|---:|---:|
| 0.05 s | 1.09 s | 1.07 s | 1.69 s | — |
| 0.25 s | 1.29 s | 1.27 s | 1.89 s | 2.07 s |

With the short frame, the later relay can decode the early relay's copy at 1.76 s, before its 1.87 s forwarding deadline. With the long frame, the early relay starts at 1.89 s and its copy would complete at the later relay at 2.16 s. The later relay's timer fires at 2.07 s and the half-duplex radio starts transmitting. Arrival alone cannot cancel a pending copy.

## Wire admission and time boundaries

`DbrAdmission.test` sends controlled byte vectors as real acoustic UDP broadcasts. Effective one-way delivery is 70 ms. A received base copy at 1 s with 30 m progress gives the relay an initial deadline of 1.8 s.

- A higher-progress copy at 1.1 s advances the timer to 1.7 s. Reversing the two incoming budgets leaves that schedule unchanged and proves the first copy supplies the outgoing budget.
- A shallower zero-budget copy cancels one tick before or exactly at 1.8 s. A frame completing one tick after the deadline cannot stop the prior submission.
- A flooding-coded copy cannot reserve a DBR identity. The next valid copy with that identity enters the pending queue.
- A conflicting payload or out-of-range depth cannot cancel the pending forward. A matching equal-depth copy can.
- Progress equal to R gives zero hold. A later calculated deadline cannot move an existing timer.

The after-deadline radio control only claims the relay submission already occurred. The relay's switch to transmit mode can prevent decoding of the late copy.
