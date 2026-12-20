# Runtime ranging and DBR forwarding

For three-dimensional localization with noisy displacement, depth and acoustic
range measurements, see the [sensor fusion study](FUSION.md).
The [adaptive ranging study](ADAPTIVE-RANGING.md) uses position uncertainty
as feedback to control the acoustic request rate.
The [waypoint navigation study](WAYPOINT-NAVIGATION.md) uses fused estimates
to guide a moving vehicle with uncertainty-aware waypoint acceptance.
The [anchor selection study](ANCHOR-SELECTION.md) chooses acoustic anchors
using expected position covariance reduction and optional failed-anchor deferral.

![Only sequences 1 and 3 cross the relay while its position is valid.](doc/figures/fix.svg)

Follow the sequence numbers in the [illustrated comparison](doc/index.rst).

The relay runs sequential two-way ranging against four static synthetic
anchors. Its estimator consumes the ranges in a survey shifted upward by
86 m. Three configurations exercise a 90 m ideal configured depth, a 4 m
replayed depth, and the live estimate derived from that survey. The four
5 B observations start at 2.43 s and repeat every 2 s. The origin anchor is
stopped at 3.471575900 s and restarted at 6.471575900 s.

Enable the `RuntimeRoutingShowcase` feature, build INET and run from this
directory with a matching mode:

```sh
result_dir=$(mktemp -d)
for config in DbrIdeal DbrReplayBias DbrLive; do
    inet --debug -u Cmdenv -c "$config" -r 0 --result-dir="$result_dir" || exit 1
done
python3 ../underwaterrouting/summarize.py --runtime-estimates "$result_dir"
```

The CSV capture contains nanosecond event ticks, packet identities,
estimator revisions and radio transmission start and end events. The
summarizer matches the IDs, checks the four offers, computes error only over
valid intervals and reports incomplete transmissions. A run with
`*.recordCapture = false` supplies the control for observation effects.
The acoustic paths, position and survey bias are synthetic.

With OMNeT++ 6.5.0, seed set 0 and nanosecond ticks, debug and release
gave the same summary. The recorder-on and recorder-off runs had identical
node scalar results in each configuration.

| Relay depth | Offered | Forwarded and delivered | Mean delivered age |
|---|---:|---:|---:|
| Ideal, 90 m | 4 | 0 | — |
| Replay, 4 m | 4 | 4 | 0.94 s |
| Live, biased survey | 4 | 2 | 0.94 s |

The live relay forwarded identities (42, 1) and (42, 3) at 5.3 and
9.3 s. The sink received them 70 ms later. The first valid position
appeared at 2.561575900 s, was withdrawn at 5.743151800 s and recovered
at 8.214727700 s. Validity covered 49.668482% of the 10 s horizon.
The time-weighted position error was approximately 86 m. The relay made
16 ranging transmissions totaling 544 B and 4.352 s of airtime. The last
anchor radio still transmitted at the horizon, so its reported airtime is
clipped and its incomplete count is one.
