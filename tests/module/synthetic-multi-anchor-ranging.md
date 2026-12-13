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

The focused debug run selected `SyntheticMultiAnchorRanging_1.test` and
completed one positive and five expected-rejection configurations. The
relevant output is `/tmp/maritime11/modulesfinal-debug.log`.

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

In the same debug selection, `RuntimeRangePosition_1.test` completed four
configurations and `RuntimeRangePositionLinked_1.test` completed seven
positive and four expected-rejection configurations. The focused pure solver
unit test also passed in `/tmp/maritime11/unitsfinal-debug.log`. These runs
used the debug library rebuilt in `/tmp/maritime11/debug4`. Release-mode
results remain to be recorded.
