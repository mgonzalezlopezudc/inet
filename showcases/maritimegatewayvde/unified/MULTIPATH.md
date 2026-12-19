# Can a second route rescue the observation?

**Yes, when the failure affects only the first route.** With the gateway
sending UDP to an unbound port, neither UDP copy reached the application.
Changing only the routing policy delivered the same record via terrestrial
VDE 52.51 ms after service began. Both paths still depend on a working
gateway and shore host. This experiment measures a deterministic failure,
not the probability of independent outages.

```mermaid
flowchart LR
    S["🌊 Sensor<br/>record 42 / 0"] -->|"Optical · 0.768 ms"| G["⚓ Gateway<br/>service starts at 64 s"]
    S -->|"Acoustic · 183.467 ms"| G
    G -->|"First copy · UDP"| X["✕ Port 3999<br/>no listener"]
    G -->|"1 µs later · VDE-TER"| B["📡 Shore bridge"]
    B -->|"UDP port 3000"| R["✓ Sink<br/>one observation"]
    R -.->|"UDP receipt"| G
```

*Figure 1. RecoverTer.* The source sends at 63 s. Underwater times are
relative to generation. Both copies wait in the same queue. The figure
shows the observed arrival order. The gateway uses record bytes and
pending feedback, so it needs no mapping between underwater and surface
interfaces.

## How to read the comparison

The source uses its existing optical transmission and acoustic replication.
The gateway normally chooses the fastest feasible service. Enabling
`diversifyCopies` makes it try the best remaining service when a second
byte-identical record would reuse a bearer still awaiting confirmation.
It keeps the original choice if the alternatives are closed or would miss
the deadline. The option requires adaptive selection and feedback. It
creates no packets and adds no waiting time.

| Case | Surface handoffs | Copies at shore | What changed |
|---|---|---:|---|
| SingleCopy | UDP | 1 | Acoustic replication off |
| SamePath | UDP, UDP | 2 | Diversity off |
| SplitTer | UDP, terrestrial | 2 | All four services open |
| SplitSat | UDP, satellite | 2 | Terrestrial closed |
| SplitBundle | UDP, BPv7 | 2 | Both VDE services closed |
| SolePath | UDP, UDP | 2 | Only UDP open |
| ShortDeadline | UDP, UDP | 2 | Three-second lifetime |
| ConfirmedPath | UDP, UDP | 2 | Second service after 20 µs, first reply at 13.06 µs |
| SplitRadio | Terrestrial, satellite | 2 | UDP closed |
| MissBoth | UDP, UDP | 0 | Wrong destination port, diversity off |
| RecoverTer | UDP, terrestrial | 1 | Same wrong port, diversity on |

In SplitRadio the sink received the first copy at 64.052508 s and the
duplicate at 96.420669 s. In SplitBundle the direct sink and bundle sink
each counted one unique record. Comparing the complete bytes across both
captures gives **one distinct observation**. Adding their unique counts
would double the result.

The [receipt](RECEIPTS.md) identifies the observation but carries no path
identifier. After two handoffs for one identity the gateway credits neither
path for subsequent replies. Even RecoverTer gives no learning credit.
ConfirmedPath retains the update received before the second handoff.
This policy handles a pair of copies. It does not track arbitrary fan-out.

## Reproduce

From the repository root with INET active, use fresh result directories.

```sh
for mode in release debug; do
    python3 tests/maritime/campaign.py "/tmp/multipath-$mode" --mode "$mode" \
        --pattern 'maritimegatewayvde/unified/multipath.ini:' --jobs 3 &&
    python3 showcases/maritimegatewayvde/unified/check_multipath.py "/tmp/multipath-$mode"
done
```

All eleven cases passed in both builds. The checker compares generation,
admissions, handoffs, both shore captures and feedback counts. A separate
release check confirmed that enabling diversity without feedback fails at
initialization.
