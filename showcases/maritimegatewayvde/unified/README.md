# Four ways to reach shore

[Transmitted receipts](RECEIPTS.md) compare local delivery signals with
UDP confirmations returned from shore for all four forward services.
[Multipath delivery](MULTIPATH.md) tests whether sending a second copy
over a different service recovers an observation when UDP fails.

The surface gateway can send each observation over UDP, terrestrial VDE,
allocated satellite VDE or a scheduled BPv7 link. It has one paced queue.
Each decision compares the services available for the **same record**.
The [adaptive comparison](../adaptive/README.md) supplies the underwater
links and VDE radio settings. The added bundle agent shares the gateway's
Ethernet link with direct UDP and holds accepted records until a contact opens.

Enable `UnifiedObservationShowcase`, build INET and run from this directory
with the OMNeT++ and INET environments active.

```sh
python3 check.py --run release "$(mktemp -d)"
mkdir -p results
inet --release -u Cmdenv -c UnifiedSequence -r 0
```

The checker runs nine configurations for 123 simulated seconds each at
seed set 0. To check saved results, pass the directory without `--run`.
All delays, energy costs and probabilities used to rank services are
synthetic scenario inputs.

| Configuration | What changes | Expected result |
|---|---|---|
| UnifiedUdp | All four services are ready at 64 s | UDP has the shortest estimated delay |
| UnifiedTer | Lower the UDP delivery probability | Terrestrial VDE wins |
| UnifiedSat | Lower both terrestrial and UDP probabilities | Satellite VDE wins |
| UnifiedDtn | Rank by probability per joule | BPv7 wins and delivers after 82 s |
| UnifiedMissed | Move the contact beyond the record deadline | One admission, one gateway expiry and no receipt |
| UnifiedSequence | Open one service at each successive opportunity | Four receipts via four different services |
| UnifiedDeadline | Queue four observations before service, then add a fifth | Order 0, 1, 2, 3, 4 |
| UnifiedFresh | Maximize local freshness gain, reserving every second opportunity for FIFO | Order 3, 0, 4, 1, 2 |
| UnifiedTwoSources | Add source 43 at 70 s | Its first record wins at 78 s |

## What the gateway knows

`MarineUnifiedMultiBearerGateway` requires `exactRecordSelection = true`.
By default it uses the inherited queue discipline. To try the freshness
policy, set `maximizeFreshnessGain = true` and `udpOldestFirstInterval = 2`.
Despite its historical name, the interval counts handoffs across all four
services. On each second opportunity the oldest eligible record wins.
On the other opportunities, the gateway selects the largest positive
advance over the newest generation timestamp it has handed off for that
source, starting at simulation time zero. Earlier arrivals break ties.
Late older records cannot move that reference backwards. History resets
on start. Exceeding `maxFreshnessSources` fails the simulation.

For example, the first four records are generated at 63, 66, 69 and 72 s.
When service opens at 74 s, sequence 3 advances the timestamp by 72 s.
At 76 s, FIFO selects sequence 0, even though a fifth record has arrived.
The gateway can only estimate the potential gain at shore. A lost
transmission or long bundle wait means the receiver may have older data.

## Read the captures

Each run writes two CSV files. The plain file records the UDP sink, including
the bridges from both VDE services. The `-dtn.csv` file records the BPv7 sink.
They share the same source, queue, handoff and completion rows. Count those
rows once. The handoff readiness bits are UDP 1, terrestrial 2, satellite 4
and BPv7 8. A mask of 15 means all four are locally eligible. It says
nothing about final delivery.

The checker matches the complete observation bytes to each receiving sink
and checks terminal results independently. In `UnifiedSequence`, satellite
sequence 2 reaches shore after BPv7 sequence 3. Treat the two sinks as
separate consumers if adapting the setup for replicated observations.

![Four service handoffs and their arrival order at shore](../../maritimecapstone/report/services.svg)

The two columns show independent event times rounded to milliseconds.
The crossing arrows show record 3 overtaking record 2. See the
[observatory report](../../maritimecapstone/report/README.md) for the
contact timing and freshness experiments.

## Learn from shore receipts

Run `python3 check_online.py --mode release` from this directory. The four
cases in [online.ini](online.ini) offer five records with the same initial
estimates. Each uses an optimistic 0.5 s estimate for a bundle transfer.

| Case | Services in handoff order | First shore receipt | Confirmed in time |
|---|---|---:|---:|
| FixedPrior | Five bundles | 82.000 s | Feedback off |
| Online | One bundle, four UDP | 66.001 s | 4 |
| Patient | Five bundles | 82.000 s | 5 |
| OnlineEnergy | Bundle, satellite, three UDP | 69.001 s | 3 |

With a 1 s budget, the first bundle times out while the relay waits for
contact. Its probability estimate falls from 1 to 0.25. With a 30 s
budget, all five bundles are confirmed in time. All cases deliver every
record. The timeout changes the estimate used for later decisions. It
does not withdraw a queued bundle or request a new copy.

The gateway listens directly to the configured sink modules. This ideal
feedback has zero return delay and no return traffic. Each sample updates
the estimate with 75% of the new value and 25% of its previous value.
Success requires matching bytes strictly before both the timeout and record
expiry. Only successes update delay. The optional energy estimate uses 2 W
times the observed wait up to the timeout as a proxy for waiting cost.
Actual battery draw is a separate measurement. Repeated handoffs before
confirmation make attribution ambiguous, so the gateway discards the sample.
It retains identity guards until record expiry and fails on capacity exhaustion.
Leaving `feedbackSinks` empty keeps estimates fixed.
