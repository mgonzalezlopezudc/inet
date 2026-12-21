# Sequential exchange and restart

The requester sends to responder 2 at 100 ms and receives its reply at 744 ms.
It then sends to absent responder 3 at 754 ms. The requester stops at 1 s,
after transmission starts and before its deadline. It restarts at 1.25 s,
selects the first anchor after the configured 10 ms interval, and sends a new
request with sequence 3 at 1.26 s. Its reply produces the second observation
at 1.904 s. There is no unavailable observation for the canceled exchange.

```mermaid
sequenceDiagram
    participant A as Requester
    participant B as Responder 2
    A->>B: Request sequence 1 at 100 ms
    B-->>A: Reply, complete at 744 ms
    A->>A: Request sequence 2 to absent responder 3 at 754 ms
    A->>A: Stop at 1 s, restart at 1.25 s
    A->>B: Request sequence 3 at 1.26 s
    B-->>A: Reply, complete at 1.904 s
```

The fixture checks the transmitted private wire keys, radio start times and
both observations. The previous endpoint required an external trigger and did
not provide this automatic sequence. The assertion does not establish field
accuracy. The restart case passed in debug and release.

## Missing and replayed replies

[SyntheticMultiAnchorFailure.test](SyntheticMultiAnchorFailure.test) leaves
anchor b absent and stops anchor a from 2 to 3.25 s. A third radio at a’s
position replays the first reply. The requester radio must pass both replays
up to the endpoint, so radio loss cannot hide an incorrect acceptance.

| Request | Anchor | Reply at the requester | Expected observation |
|---|---|---|---|
| 1 | a | 744 ms | 30 m |
| 2 | b | None | Invalid at 1844 ms |
| 3 | a | Sequence 1 at 2892 ms, then sequence 3 at 3242 ms | Invalid once at 2944 ms |
| 4 | b | None | Invalid at 4044 ms |
| 5 | a | 5088 ms | 30 m |

The first replay has the wrong sequence. The second has the correct sequence
but arrives after timeout. Both must leave the acquisition schedule intact.

Run from the INET root in the active simulation environment.

```sh
opp_run_protocol_tests --load ./inet.opp -p inet --no-build -m debug \
    -w '^tests/protocol/ranging$' -f '(^|/)SyntheticMultiAnchor(Exchange|Failure)\.test$'
```
