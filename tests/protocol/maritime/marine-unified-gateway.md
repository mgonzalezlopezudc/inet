# Four-service observation selection

The [gateway protocol test](MarineUnifiedGateway.test) checks the private
application contract of `MarineUnifiedMultiBearerGateway`. The gateway must
score four services for the same observation, keep the satellite and terrestrial
requests independent, and preserve the original bytes at both shore consumers.
The [production configuration](../../../showcases/maritimegatewayvde/unified/omnetpp.ini)
supplies the radio links, VDE services and bundle agents.

## What changed

The satellite and DTN gateway types previously extended the UDP and
terrestrial gateway separately. Neither could issue both satellite VDE and
BPv7 requests. The combined type was absent, so the parent tree cannot
instantiate this test. Existing satellite and bundle fixtures exercise
their respective paths independently.

The unified gateway and satellite gateway each construct a satellite
service that owns the SAT socket and duplicate history. The original DTN
gateway has no satellite service. The shared queue passes one candidate
index through all four readiness checks, including lifetime and
outstanding-request constraints.

The optional freshness policy estimates a local generation-time advance.
For each ready observation, subtract the newest generation time previously
handed off for its source from the candidate's generation time and floor the
gain at zero. The initial reference is zero. Ties follow arrival order.
The test reserves every second handoff for the oldest eligible observation.
Neither a bundle admission nor a radio acknowledgement proves delivery.

## Six opportunities

The simulation runs for 123 s with seed set 0. Source 42 sends sequences
0 through 4 at 63, 66, 69, 72 and 75 s. Source 43 sends sequence 0 at
70 s. The synthetic delay estimates make BPv7 the first choice, then SAT,
UDP and TER in that order. The gateway must leave two seconds between
handoffs. The readiness mask uses UDP 1, TER 2, SAT 4 and DTN 8.

```text
 Time    Gateway       BPv7       Satellite     UDP      Terrestrial    Mask
 74 s    42/3 --------> admit                                           15
 76 s    42/0 -------------------> pending                               7
 78 s    43/0 --------------------------------> send                     3
 80 s    42/1 -----------------------------------------> request         2
 82 s                   contact opens
 82 s    42/4 --------------------------------> send                     3
 84 s    42/2 --------------------------------> send                     3
 96.421 s                          shore receives 42/0
101.192 s                          satellite service completes
```

The DTN admission window closes at 75 s. Its separate onward contact opens
at 82 s for the record already admitted at 74 s. The older 42/0 uses the
reserved FIFO opportunity at 76 s. At 78 s, 43/0 advances its own source
reference by 70 s, more than the three seconds offered by 42/4. The SAT
request is still pending when terrestrial VDE accepts 42/1 at 80 s, during
a gap in the UDP window.

The observer checks the handoff time, source, sequence, bearer and mask at
every opportunity. It matches each asynchronous completion to its service
and request identifier, checks the complete wire bytes against the original
offer and requires one receipt at the intended shore consumer for every
source and sequence. A missing, repeated or corrupted record fails the test.

Release and debug runs both delivered all six observations. Five arrived
at the direct shore sink and one at the bundle sink. The satellite receipt
preceded service completion by about 4.77 s. The times in the diagram are
rounded to the nearest millisecond. This fixture covers deterministic
scheduling over synthetic channels. It does not validate the probabilities,
estimate receiver age from feedback or exercise failover after a service
refusal.

## Reproduce

With the matching OMNeT++ and INET environments loaded, run from the project
root. The test uses configuration `FourServices`, run 0, and the generated
work directory `tests/protocol/maritime/work/MarineUnifiedGateway`.

```sh
for mode in release debug; do
    make -C src MODE="$mode" -j4 || exit 1
    opp_run_protocol_tests --load ./inet.opp -p inet -m "$mode" --no-build \
      -w '^tests/protocol/maritime$' -f 'MarineUnifiedGateway\.test$' || exit 1
done
```
