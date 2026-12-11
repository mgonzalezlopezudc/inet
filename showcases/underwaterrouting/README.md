# Underwater forwarding at a coastal observatory

A seabed sensor sends three five-byte records to the shore-facing sink over a shared acoustic channel. One or two intermediate stations can relay them. The void configuration removes both relays and keeps the source and sink positions fixed.

Flooding schedules the first copy seen by each relay using a seeded jitter stream. DBR uses progress toward the surface to schedule its transmission and can cancel on hearing an eligible echo. The offered records, geometry and radio setup are matched within each pair. The profiles use their own access timers.

With the INET environment loaded, run these commands from this directory:

```sh
result_dir=$(mktemp -d)
for config in FloodingSparse DbrSparse FloodingDense DbrDense FloodingVoid DbrVoid; do
    inet --debug -u Cmdenv -c "$config" -r 0 --result-dir="$result_dir" || exit 1
done
python3 summarize.py "$result_dir"
```

| Configuration | Unique deliveries | Sink duplicates | Mean delay (s) | Frames | Frames per delivery | Airtime (s) |
|---|---:|---:|---:|---:|---:|---:|
| FloodingSparse | 3 | 0 | 1.847220 | 6 | 2 | 0.30 |
| DbrSparse | 3 | 0 | 0.556295 | 6 | 2 | 0.30 |
| FloodingDense | 3 | 3 | 1.135694 | 9 | 3 | 0.45 |
| DbrDense | 3 | 0 | 0.556295 | 6 | 2 | 0.30 |
| FloodingVoid | 0 | 0 | — | 3 | — | 0.15 |
| DbrVoid | 0 | 0 | — | 3 | — | 0.15 |

These are deterministic results from one offered workload. Every acoustic frame contains 98 modeled bytes, including 5 application bytes and 30 overlay bytes. Both overlay algorithms use data frames alone. The summary checks acoustic airtime against the radio's measured transmission-state intervals. It reports mean delay when every offered record arrives before the next offer. Electrical energy requires a configured power consumer.

See the [qualification evidence](../../doc/project/evidence/model/acoustic/underwater-routing-design.md) for the debug and release checks and the separate AODV timer probe.
