# Adaptive maritime observation delivery

This showcase sends synthetic observations through an underwater optical or acoustic interface, one surface gateway and a common shore observation sink. The gateway can use wired IPv4 UDP, acknowledged terrestrial VDES or an allocated VDES satellite uplink.

The source and gateway make separate decisions. Each works with its own configured probabilities, estimated delays and incremental attempt costs. An application contact window controls submission eligibility. TER and SAT still perform their own access and acknowledgment. The common shore sink records actual deliveries.

## Topology

```mermaid
flowchart LR
    S[Observation source] -->|Acoustic or optical UDP| G[Surface gateway]
    G -->|Wired UDP| R[Shore sink]
    G -->|TER request| T[Vessel and terrestrial station]
    G -->|Allocated SAT request| A[Vessel and satellite]
    T -->|Shore UDP bridge| R
    A -->|2 s ground delay and UDP bridge| R
```

The two underwater links are isolated. The source selects the physical interface and its own IPv4 source address. The gateway uses the same MAC address on the two isolated links, so GlobalArp resolves its common `10.0.1.2:2000` ingress to a MAC address that can receive on either link. The gateway binds one observation socket and owns one queue. Each shore bridge forwards the original bytes to the same observation sink on UDP port 3000. The source and gateway stay 10 m apart. The vessel and satellite reuse the qualified allocated SAT fixture, with the control due at 62 s. The optical medium allows up to 2 ms of transmission time at 1 Mbit/s.

## Run the composition checks

Enable the `AdaptiveObservationShowcase` feature and build INET. The fixture uses no electrical consumers.

```sh
result_dir="$(mktemp -d)"
for config in ShoreUdp ShoreTer ShoreSat ShoreClosed; do
    inet --debug -u Cmdenv -f omnetpp.ini -c "$config" -r 0 --result-dir="$result_dir"
done
```

Each run generates one 10 B observation, source 42 and sequence 0, at 63 s. The recorder tracks its wire bytes through both IP endpoints and the selected service. All times in the following table are seconds from the matching debug build at seed set 0.

| Configuration | Source egress | Gateway admission | Handoff | Shore receipt | Local completion |
|---|---|---:|---|---:|---:|
| ShoreUdp | Acoustic | 63.183466666667 | UDP at 64 | 64.000007010000 | No acknowledgment |
| ShoreTer | Optical | 63.000768044364 | TER at 64 | 64.052507679433 | 64.185834002766 |
| ShoreSat | Optical | 63.000768044364 | SAT at 64 | 96.420669108856 | 101.191668051237 |
| ShoreClosed | Optical | 63.000768044364 | Queue expiry at 113 | No receipt | No request |

Use the same commands with `--release` and a fresh result directory. Set `*.recordCapture = false` to omit the passive CSV recorder while retaining the ordinary scalar output.

Debug and release produced byte-identical captures for all four composition controls. Each open configuration admitted and submitted one record and delivered it once. ShoreClosed admitted one record, counted one queue expiry, and had zero handoffs and receipts.

## Compare the policies

Run `Legacy`, `Earliest`, `WeightedDelay` and `WeightedEnergy` with the same four offers at 63, 66, 69 and 72 s. All runs stop at 123 s. The gateway uses a common 50 s age limit, and the adaptive source uses the same budget. The `Agreement`, `Source` and `Gateway` prefixes each add one-off controls for the three adaptive policies. Agreement keeps both selection sites available. Source controls pin UDP at the gateway. Gateway controls pin the source to acoustic so every gateway receives the same wire and ingress tick.

The analyzer joins each capture to its scalar results and verifies the offered identities, wire bytes, simultaneous readiness masks and shore receipts. It reports both 50 s and 30 s delivery thresholds. The common evaluation costs stay fixed across policies and represent configured attempt costs. Electrical consumption is outside this setup. See [the comparison results and reproduction commands](comparison.md).
