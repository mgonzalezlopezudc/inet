# Underwater forwarding at a coastal observatory

A seabed sensor sends three five-byte records to the shore-facing sink over a shared acoustic channel. One or two intermediate stations can relay them. The void configuration removes both relays and keeps the source and sink positions fixed.

Flooding schedules the first copy seen by each relay using a seeded jitter stream. DBR uses progress toward the surface to schedule its transmission and can cancel on hearing an eligible echo. VBF uses a fixed pipe from the source to the target and a score based on the configured position estimate. The offered records, geometry and radio setup are matched within each topology. The profiles use their own access timers.

With the INET environment loaded, run these commands from this directory:

```sh
result_dir=$(mktemp -d)
for config in FloodingSparse DbrSparse VbfSparse FloodingDense DbrDense VbfDense FloodingVoid DbrVoid VbfVoid; do
    inet --debug -u Cmdenv -c "$config" -r 0 --result-dir="$result_dir" || exit 1
done
python3 summarize.py "$result_dir"
```

| Configuration | Unique deliveries | Sink duplicates | Mean delay (s) | Frames | Frames per delivery | Airtime (s) |
|---|---:|---:|---:|---:|---:|---:|
| FloodingSparse | 3 | 0 | 1.847220 | 6 | 2 | 0.30 |
| DbrSparse | 3 | 0 | 0.556295 | 6 | 2 | 0.30 |
| VbfSparse | 3 | 0 | 0.813388 | 6 | 2 | 0.378367 |
| FloodingDense | 3 | 3 | 1.135694 | 9 | 3 | 0.45 |
| DbrDense | 3 | 0 | 0.556295 | 6 | 2 | 0.30 |
| VbfDense | 3 | 3 | 0.813388 | 9 | 3 | 0.567551 |
| FloodingVoid | 0 | 0 | — | 3 | — | 0.15 |
| DbrVoid | 0 | 0 | — | 3 | — | 0.15 |
| VbfVoid | 0 | 0 | — | 3 | — | 0.189184 |

The nine seed-zero summaries matched byte for byte in debug and release.
Flooding and DBR use 98 modeled bytes per frame, including a 30-byte
overlay header. VBF uses 130 modeled bytes with its 62-byte header.
All three carry the same 5-byte application payload. In the dense
VBF fixture, both relays forward and the sink receives three duplicate
copies. These results apply to the configured pipe, threshold and
airtime. The summary checks airtime against the radio's transmission-state
intervals and reports mean delay when each record arrives before the
next offer. Electrical energy requires a configured power consumer.

## Static relay estimate bias

The sparse DBR and VBF runs use one relay at 100 m depth and horizontal
coordinate x = −20 m. Four additional configurations change only that
relay's forwarding estimate. The node stays in the same position, the
acoustic path stays fixed, and each seed-zero run offers the same three
5 B records at 1, 6, and 11 s.

```sh
result_dir=$(mktemp -d)
for config in DbrSparse DbrDeeperEstimate DbrNoProgressEstimate VbfSparse VbfPipeEdgeEstimate VbfOutsidePipeEstimate; do
    inet --debug -u Cmdenv -c "$config" -r 0 --result-dir="$result_dir" || exit 1
done
python3 summarize.py --estimate-bias "$result_dir"
```

| Configuration | Configured relay estimate | Unique deliveries | Mean delay (s) | Acoustic frames |
|---|---|---:|---:|---:|
| DbrSparse | Depth 100 m | 3 | 0.556295002 | 6 |
| DbrDeeperEstimate | Depth 130 m | 3 | 0.756295002 | 6 |
| DbrNoProgressEstimate | Depth 200 m | 0 | — | 3 |
| VbfSparse | x = −20 m | 3 | 0.813387838 | 6 |
| VbfPipeEdgeEstimate | x = −25 m | 3 | 0.857715959 | 6 |
| VbfOutsidePipeEstimate | x = −25.001 m | 0 | — | 3 |

Estimating the DBR relay 30 m deeper adds 0.2 s to each forwarding
hold. An estimated depth equal to the source depth gives zero
progress and no relay transmission. VBF accepts the exact 25 m pipe
edge, where the hold is 44.328121 ms longer than in the baseline.
Moving the estimate another millimetre rejects all three records at
the relay. UDP counters confirm that all three offers reach the relay
in every run. These outcomes isolate the forwarding rules for a fixed
synthetic estimate. [Qualification evidence](../../doc/project/evidence/model/acoustic/underwater-routing-design.md#static-relay-estimate-bias).

## AODV on the sparse route

Enable the `AODV` feature and run the [AODV configurations](aodv.ini) from
the same directory. The UDP source offers three 5 B payloads at 1, 6 and
11 s on the same sparse geometry and acoustic channel. In the void
control, the relay is moved outside acoustic range.

```sh
result_dir=$(mktemp -d)
for config in AodvAcoustic AodvDefaultTimers AodvVoid; do
    inet --debug -u Cmdenv -f aodv.ini -c "$config" -r 0 --result-dir="$result_dir" || exit 1
done
python3 summarize.py --aodv "$result_dir"
```

| Configuration | Deliveries | Mean delay (s) | Data frames | Control frames | Control bytes | Total airtime (s) |
|---|---:|---:|---:|---:|---:|---:|
| AodvAcoustic | 3 | 0.343133 | 6 | 4 | 340 | 0.405306 |
| AodvDefaultTimers | 3 | 0.343133 | 6 | 6 | 510 | 0.494694 |
| AodvVoid | 0 | — | 0 | 4 | 348 | 0.182041 |

With the 40 ms estimate, the initial discovery timer expires before the
reply arrives. That retry adds two control frames. Both runs install the
same relay next hop at the same time and reuse the route for the other
two datagrams. The AODV comparison matches the overlay's application
payload size, offer times and radio settings. It uses unicast UDP
datagrams with synthetic byte contents and its own control traffic.

The [qualification evidence](../../doc/project/evidence/model/acoustic/underwater-routing-design.md#aodv-showcase) records the route and timer settings verified in debug and release.

## Runtime relay estimates

The separate [runtime ranging comparison](../underwaterranging/) keeps the IP
topology, four offers, biased anchor survey and ranging workload fixed. It
compares a 90 m configured relay depth with a 4 m replay and a live position
estimate. A passive recorder captures the observation identities, estimator
revisions and individual radio transmissions. Run the three configurations
into one results directory, then call:

```sh
python3 ../underwaterrouting/summarize.py --runtime-estimates results
```

The position error uses the fixed laboratory relay position as ground truth.
The displayed frame bytes and airtime include separately identified ranging
and IP radios. Electrical energy and field accuracy are outside this model.
