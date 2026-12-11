# Slotted FAMA retry verification

This profile allows three retries after the initial RTS. On timeout, the
sender retains its pending upper packet and exchange identity. It takes
one bounded backoff draw per retry when the configured window exceeds one
slot. The deadline runs through receive activity and foreign reservations.
At each candidate slot, the conservative terminal boundary must fit
within the original packet age limit.

The [production retry test](SlottedFamaRetry.test) uses the same UDP and
acoustic interface composition as the [single-attempt test](slotted-fama.md).

| Case | Expected on-air requests and result |
|---|---|
| CTS absent, window one | RTS at 1, 4, 7 and 10 s. Zero RNG draws. One timeout failure at 12 s. |
| CTS absent, window four | Seed 12345 gives backoff choices 3, 2 and 2. RTS at 1, 6, 10 and 14 s with three draws. One timeout failure at 16 s. |
| First ACK lost | RTS at 1 and 9 s. DATA at 3 and 11 s. ACK at 4 and 12 s. The corrupt control's carrier episode ends at 4.46 s and defers the retry to 9 s, beyond its one-slot backoff. The second exchange completes with the same identity and one total UDP delivery. |
| Foreign RTS during backoff | The same three draws apply. A foreign RTS at 5 s postpones the next local RTS from 6 to 8 s. The final two RTS frames start at 12 and 16 s. |
| First available slot at 56 s | The conservative terminal boundary is 61 s, exactly the age limit of the packet admitted at 1 s. The RTS starts at 56 s and the simulated absence of CTS gives one failure at 58 s. |
| First available slot at 57 s | The attempt would end beyond 61 s. The station reports one age failure at 57 s without a transmission or random draw. |
| Conflicting DATA under a new grant | A fixture retransmits sequence zero with a modified service byte and a correct FCS. The receiver grants CTS and refuses the changed DATA without ACK. An exact reproduction under another grant earns an ACK with no second UDP delivery. |
| Full one-entry history | The same timeline offers a different sequence under the first new grant. No ACK follows that DATA. The exact duplicate under the next grant still earns an ACK with no second delivery. |
| Stop or crash with an outstanding RTS | The source starts sequence zero at 1 s, shuts down at 1.5 s, and restarts at 5 s. The newly generated packet uses sequence one and completes at the peer. Neither lifecycle control retries sequence zero or consumes a backoff draw. |

The seed check uses a dedicated OMNeT++ RNG. An independent
`std::mt19937` calculation with seed 12345 yields the expected window-four
choices by taking the low two bits of each output and adding one. The
test checks the stream draw count and the actual starting slots.

The receiver keeps a bounded history for accepted DATA identities. An
exact duplicate under a new matching grant can receive an ACK without
a second delivery. Receipt of a later foreign control or the start of
a backoff never refreshes this history.
