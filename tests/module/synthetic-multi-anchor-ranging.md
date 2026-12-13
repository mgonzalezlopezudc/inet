# Sequential synthetic ranging

The fixture sends a request to responder 2 over an acoustic radio and receives
its reply. At 754 ms it sends to absent responder 3. Its 700 ms deadline
expires at 1454 ms. The next request begins at 1464 ms with responder 4.
A third radio injects an old responder-3 reply while that request is pending.
The probe requires the responder-4 timeout and observation at 2164 ms.

The probe checks the actual private wire keys, departure times, and the valid
and unavailable observation groups. The test does not model field accuracy or
overlapping transmissions. Before sequential acquisition existed, this
configuration could not initiate a round without external request messages.

The debug and release runs of `SyntheticMultiAnchorRanging_1.test` completed
four positive and five expected-rejection configurations. An external trigger
at 150 ms adds one refusal and leaves the pending exchange intact.

| Runs | Stimulus | Observed requests and groups |
|---|---|---|
| 0 | Three anchors with one stale reply | Three requests and the three observations described above |
| 1–5 | Duplicate ID, nonnumeric rate, requester as anchor, external mode with a list, overflowing interval | Initialization rejects each input |
| 6 | Deadline at 200 ms, radio busy through 372 ms | Skip responder 3 at 300 ms, transmit sequence 2 to responder 4 at 400 ms, two refusals including the external trigger |
| 7–8 | Deadline and TX end at 372 ms, default order then TX priority −1 | Sequence 2 goes to responder 3 at 382 ms in both orders, with only the external refusal |

Runs 6–8 end at 450 ms with the second request in flight. None produces
an observation. The two event orders use the production deadline timer and
a fixture radio overriding the priority of its transmission timer.

`RuntimeRangePosition_1.test` drives a bound estimator directly. It checks a
tetrahedral five-anchor fit, rejects an invalid group without changing the
result, and observes expiry immediately before and after the expiry event.
It also tests an equal-time conflict, a coplanar set, a large residual and
translated coordinates. The input ranges are mathematical controls.

`RuntimeRangePositionLinked_1.test` binds the real endpoint and estimator in
one node and obtains its ranges from four radios. Its second positive case
stops the estimator while the second exchange is in flight, lets that reply
arrive while down and verifies recovery with fresh measurements. Further cases
stop the producer after a fix, check withdrawal and restart from the first
anchor, and exercise both producer-first and estimator-first shutdown. A
producer crash and an estimator crash exercise their independent restart
paths. A separate module attempts ingress and withdrawal and cannot alter the fix.
Four configuration cases reject a missing reciprocal path, a different frame,
different anchor identities and two endpoints claiming one estimator. These
are laboratory observations and do not establish field accuracy.

In both build modes, `RuntimeRangePosition_1.test` completed five
configurations. The fifth queries a valid fix at the expiry tick of an
unavailable observation. Only the four contributing ranges determine when
the fix expires. In both modes, `RuntimeRangePositionLinked_1.test` completed seven
positive and four expected-rejection configurations. The focused pure solver
unit test also passed in both modes.
