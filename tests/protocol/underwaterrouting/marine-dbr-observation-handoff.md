# DBR delivery to a DTN observation gateway

Enable both MaritimeDbrHandoff and MaritimeDtnGateway for this integrated test.
The [UDP-only case](marine-dbr-udp-handoff.md) exercises the base gateway independently.

The handoff carries the original serialized maritime observation from a DBR
source to a local DTN gateway. The source's DBR origin and sequence become the
observation source and sequence. Its creation tick becomes the observation
creation time. The sink delivers an indication only after accepting the DBR
identity and checking its lifetime and duplicate state.

The parent supports the DBR packet path and the DTN gateway independently.
It has no path from a unique DBR sink delivery into the gateway queue.
The test adds a real acoustic source and sink, a local UDP adapter, an
existing DTN gateway and its BPA. A listener checks the actual bytes at
source, sink, adapter and gateway. The BPA admission scalar confirms that the
gateway handed the observation to the BPA.

```mermaid
sequenceDiagram
    participant S as DBR source
    participant R as DBR sink
    participant A as Local adapter
    participant G as DTN gateway
    participant B as BPA
    S->>R: DBR packet with serialized observation
    R->>R: Check lifetime and commit unique identity
    R->>A: Identity, creation, expiry and unchanged observation
    A->>A: Validate envelope, identity and deadline
    A->>G: Local UDP handoff of the same bytes
    G->>B: Bundle request with observation ADU
    B-->>G: Admission result
```

The source offers identity (42, 0) at 1 s with five payload bytes. The
positive case requires one byte-identical handoff and one BPA admission.
The malformed case uses an ordinary DBR source, so its five raw payload bytes
cannot be decoded as a maritime observation. The adapter refuses it and the
gateway receives nothing. The expired case uses a 10 ms age limit, shorter
than the acoustic delivery time, and requires the DBR sink to reject it before
the adapter. Separate initialization cases reject mismatched age limits, a
source payload limit too small for the complete 28-byte envelope, and a
gateway address that is not local to the node. In the seventh case, an
independent UDP sender replays the source's exact DBR packet. The sink counts
one duplicate and the gateway and BPA each see only one observation.

The test uses the real acoustic radio, UDP, gateway queue and BPA. It does not
establish shore delivery, a relay holding decision, or field propagation
accuracy. Existing DbrEstimateReplay.test exercises DBR duplicate and
expiry behavior. The integrated scenario supplies the relay and scheduled
contacts.

The seven cases ran in debug and release with the matching fresh library and
the MaritimeDbrHandoff feature enabled. The native test runner reported one
test file passed in each mode. Each simulation batch had four successful
scenarios and the three expected initialization errors. The monitor compared
the byte sequence at every handoff. In both modes the positive case recorded
one gateway acceptance and one BPA admission. The duplicate case recorded one
DBR duplicate, one adapter handoff, one gateway acceptance and one BPA
admission. The malformed and expired cases recorded no gateway acceptance.

The generated `MarineDbrObservationHandoff/test.out`, `test.err` and
`case-*.sca` files contain the simulation and scalar evidence. The runs used
nanosecond resolution and the default seed. The diagram rendered in Mermaid.

For each mode, the isolated run generated the fixture, linked it to that
mode's library, and invoked `opp_test run`. The following shows the debug
invocation from the checkout root. The release invocation used
`MODE=release`, `-lINET`, and the unsuffixed executable in a separate
`handoff-release` work directory.

```sh
source ./.envrc
work=$(mktemp -d)
opp_test gen -w "$work" tests/protocol/underwaterrouting/MarineDbrObservationHandoff.test
(
  cd "$work/MarineDbrObservationHandoff"
  opp_makemake -f --deep -I "$INET_ROOT/src" -L "$INET_ROOT/src" -lINET_dbg
  make -j2 MODE=debug
)
opp_test run -w "$work" \
  -p "$work/MarineDbrObservationHandoff/MarineDbrObservationHandoff_dbg" \
  -a -u Cmdenv -n "$INET_ROOT/src:$INET_ROOT/examples:$INET_ROOT/showcases:$INET_ROOT/tutorials:$INET_ROOT/tests/networks:$INET_ROOT/tests/validation:." \
  --check-signals=false -- tests/protocol/underwaterrouting/MarineDbrObservationHandoff.test
```
