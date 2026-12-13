# Scheduled observation delivery

This showcase composes a live ranging estimator, a depth-based acoustic
relay and two scheduled UDP bundle contacts. The source offers four
observations containing `water` at 2.43, 4.43, 6.43 and 8.43 s. Their
creation ticks and identities remain unchanged through the local DBR sink,
observation gateway, both bundle convergence layers and shore sink. The
recorder checks those fields and the full observation bytes at each boundary.

![Four anchors support the acoustic relay. Two scheduled contacts carry the observation from gateway to shore.](doc/figures/route.svg)

The source, relay and surface positions are (0,0,−12), (85,65,−11) and
(170,0,−10) m. Traffic radios use the checked-in generated acoustic replay.
The receive threshold permits the two relay legs while rejecting the
direct path. The ranging radios use a separate analytical acoustic medium
and a tetrahedral four-anchor laboratory survey centered on the relay.
These channels are isolated in the model. The range and depth estimates,
channel and workload are synthetic.

An anchor outage causes a live position withdrawal and recovery. The surface
node passes unique DBR arrivals to the colocated observation gateway. The
gateway admits complete observations into its local bundle agent. The first
scheduled contact is open from 11 to 12 s and the second from 14 to 15 s.
The recorder checks the chosen contact, the predicted finish and arrival
ticks, and unchanged bundle bytes on both hops.

Enable `ScheduledObservationShowcase` and build INET. From this directory,
run the fixed seed in the matching build mode:

```sh
result_dir=$(mktemp -d)
for config in DbrLive NoRelay NoFix; do
    inet --debug -u Cmdenv -c "$config" -r 0 --result-dir="$result_dir" || exit 1
done
python3 summarize.py "$result_dir"
```

The no-relay control disables forwarding. The no-fix control uses a
nonmatching responder ID so the estimator cannot obtain four references.
Both retain the same offered cohort. The horizon is 40 s, after all four
30 s observation deadlines, so missing observations have matured.

| Configuration | Offered | Received at surface | Delivered before deadline |
|---|---:|---:|---:|
| Live DBR | 4 | 2 | 2 |
| No relay | 4 | 0 | 0 |
| No fix | 4 | 0 | 0 |

With OMNeT++ 6.5.0, seed set zero and nanosecond ticks, the live run
forwarded identities (42,1) and (42,3). Their shore arrivals were
14.001992 and 14.101992 s. Their mean age was 7.621992 s. The position
was valid for 87.4171205% of the 40 s horizon, with a time-weighted
error of approximately 0.00000094 m during valid intervals.

![The two records reach the gateway four seconds apart but reach shore only 100 ms apart.](doc/figures/contacts.svg)

The blue segment covers acoustic forwarding. Teal shows the wait at the gateway, navy starts with the first bundle submission, and the orange square marks shore receipt.

Each transmitted bundle was 89 B. The first-hop forecast for both bundles
used the available remote schedule without reserving the second contact.
The second hop paced its own submissions at 14 and 14.1 s. The first
forecast arrival was 14.001936 s and actual receipt was 14.001992 s.
The difference is between the logical service budget and the configured
PPP link's transmission time. The 2 m vertical span demonstrates the
integration path and does not establish general underwater routing
performance or field accuracy.

## Regenerate the relay channel

Follow the [solver qualification instructions](../../examples/acousticchannels/README.md)
and set `INET_BELLHOP_EXECUTABLE` to the qualified executable. From the
repository root, regenerate all six directed links at three frequencies
and compare the runtime files.

```sh
fixture=tests/module/data/acoustic-generated/relay
work=$(mktemp -d)
python3 examples/acousticchannels/scripts/generate-bellhop-dataset.py \
    "$fixture/inputs/request.json" "$work/relay" --solver "$INET_BELLHOP_EXECUTABLE"
diff -r "$fixture/playback" "$work/relay/playback"
```
