# Adaptive bearer comparison

The showcase uses one source, one surface gateway and one common shore sink.
The comparison follows each observation from generation or source refusal
through gateway admission, local bearer submission, service outcome and final
receipt. A gateway request can complete before or after shore reception, so
service and delivery have separate counts.

## Run groups

| Group | Input | Compared decisions |
|---|---|---|
| Legacy, Earliest, WeightedDelay, WeightedEnergy | Four 10-byte observations at 63, 66, 69 and 72 s from source 42. Each run ends at 123 s. | Both selection sites are part of the end-to-end outcome. Gateway arrival times can differ across policies. |
| Agreement* | One observation at 63 s. | The three policies must choose optical at the source and UDP at the gateway in the qualified common windows. |
| Source* | One observation at 63 s with UDP backhaul pinned. | Earliest and WeightedEnergy choose optical. WeightedDelay chooses acoustic. The optical window and fixed scenario geometry establish the source control. The recorder observes the chosen source path. |
| Gateway* | One observation at 63 s with acoustic ingress pinned. | Identical admissions and a readiness mask of 7 establish a simultaneous local choice. Earliest chooses UDP, WeightedDelay TER and WeightedEnergy SAT. |

The 50 s primary deadline matches the approved record age and provides time
for the configured satellite service. The 30 s secondary evaluation uses the
same observations and receipts. Both deadlines are exclusive. An offer with
generation-plus-deadline after the observation horizon is right-censored. The
final delivery ratios use the matured offers, including source refusals, as
the denominator. A packet received after its deadline within the capture is
late. An offer without a receipt by the horizon is missing.

## Capture and reduction

Use the recorder's CSV output for all 13 configurations. It records exact
OMNeT++ ticks and their scale, with the version 1 serialized observation on
each payload-bearing event. The comparison validates the source and sink
totals, terminal horizon, source schedule, wire identity and exact payload
bytes across all stages. Each accepted TER or SAT request is identified by its
bearer and local request ID. A service outcome is attached only to its matching
handoff. For gateway readiness the mask uses bit 0 for UDP, bit 1 for TER and
bit 2 for SAT. On each source send, bit 0 represents acoustic and bit 1
optical. The recorder checks interface state, carrier, address, IPv4 size
and optical window at that tick. Agreement and source discrimination
controls require both opportunities before checking the selected bearer.

Equal shore copies count as one delivered observation at the first receipt.
The duplicate count remains visible. Conflicting wire bytes, unmatched
identities and incomplete totals produce an unknown result and a nonzero exit
status. The script compares configuration groups separately and verifies each
group's generation schedule and offered bytes. Each companion scalar file
must identify the single selected configuration, run zero and recorded seed.
Source, gateway and shore counters must agree with the trace. The JSON
includes the run IDs, SHA-256 of both files and the supplied build mode and
revision. Keep the effective INI and the simulation logs with the results.

Delivery delay uses the first matching shore receipt minus generation time.
The median and p95 use linear interpolation of delivered observations. The
report gives sample counts and treats delay summaries as descriptive. It also
shows per-observation paths and orders final receipts by their actual
timestamps. The configured utility order is a separate prediction. Gateway
queue occupancy is integrated as a piecewise constant state over the full run
starting from an empty queue. Age of information uses the shared freshness
calculator over the same interval and remains undefined until the first
receipt. The report includes the fraction of time with a defined age.

Every accepted handoff incurs one common evaluation charge, including a
failed or undelivered attempt. Use 2 J for acoustic, 0.5 J for optical, 0.1 J
for UDP, 1 J for TER and 3 J for SAT. With zero delivered application bytes the
ratio is undefined. These fixed evaluation costs describe a synthetic
comparison under the same charging rule for every policy. Measuring
electrical consumption requires energy consumers and a separate experiment.

## Reproduce the comparison

Run the four full-path and nine control configurations from this directory.
Use one consistent mode, seed set and build for a results directory. Capture
all 13 file pairs as `<configuration>.csv` and `<configuration>.sca`. From this directory, analyze
separate debug and release directories with their respective mode and
revision. The example uses seed set zero.

```sh
python3 compare-bearers.py results --mode debug --seed 0 --revision "$(git rev-parse HEAD)" > comparison.json
python3 -B -m unittest discover -s . -p testcomparebearers.py -v
```

The deterministic suite has one run per condition and supplies no independent
run uncertainty. A stochastic extension would require matched seed-level
workloads and compute uncertainty across paired runs. These results establish
the behavior of the configured scenario and the utility controls.

## Debug and release result

The seed-set-zero comparison reconciled 13 scalar runs and 13 captures in
each build mode. The 13 debug captures matched their release counterparts
byte for byte.
Every policy delivered four unique observations. There were no source
refusals, missing observations, right-censored offers or duplicate shore
receipts. Peak queue occupancy was one record in each run.

| Policy | Acoustic / optical / UDP / TER / SAT handoffs | Timely at 50 s | Timely at 30 s | Median delay (s) | AoI coverage | Evaluation cost (J per delivered byte) |
|---|---:|---:|---:|---:|---:|---:|
| Legacy | 0 / 4 / 4 / 0 / 0 | 4/4 | 4/4 | 0.000775 | 47.967% | 0.06 |
| Earliest | 0 / 4 / 4 / 0 / 0 | 4/4 | 4/4 | 0.000775 | 47.967% | 0.06 |
| WeightedDelay | 4 / 0 / 0 / 4 / 0 | 4/4 | 4/4 | 0.432508 | 47.925% | 0.30 |
| WeightedEnergy | 0 / 4 / 0 / 3 / 1 | 4/4 | 3/4 | 1.099174 | 46.299% | 0.20 |

![Three terrestrial receipts precede the first record's satellite receipt.](doc/figures/order.svg)

Vertical ticks mark generation, circles mark shore receipt and the square
marks completion of the satellite request.

WeightedEnergy handed sequence 0 to SAT at 64 s. The remaining records used
TER while the SAT request was outstanding. Sequence 0 reached shore last,
at 96.420669108856 s, which was 33.420669108856 s after generation. All eight
acknowledged handoffs across the two weighted full-path runs completed with
service result zero. The nine isolated controls matched the expected
winners. The agreement and isolated gateway runs observed every gateway
bearer locally ready at 64 s.
