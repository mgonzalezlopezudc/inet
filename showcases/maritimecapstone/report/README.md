# Smart Ocean Observatory

**INET maritime experiments · 19 December 2026 · Development build based on `8ae480ada3`**

The first seabed observation was the last to reach shore. It waited for a satellite allocation while five later observations took the coastal link. **All six arrived**, yet the shore station spent the first 111 seconds without a reading from the seabed sensor. Opening an earlier ground contact cut that wait by 30 seconds.

This report follows the implementation from the original satellite experiment through the integrated observatory. Timings and counts are from controlled simulations. The final sections cover the companion experiments and how to reproduce them.

![Two underwater sources, one buoy queue, two backhaul paths and a ground relay serving shore](path.svg)

*Figure 1. The integrated network. The sensor can use optical or acoustic transmission. The autonomous underwater vehicle (AUV) uses acoustic transmission. Satellite and coastal traffic converge at a ground relay running Bundle Protocol version 7 (BPv7).*

## 1. Establish where delivery stopped

The original constellation example showed both vessels acquiring satellite 1 at 62.392 s and satellite 2 at 182.392 s. The two short messages reached the satellite applications. The ground relay admitted **zero bundles**. The original traffic application logged each received byte and had no output to the ground relay.

I retained this as a radio control and added a [separate observation path](../../vdes/constellation/README.md). A vessel now requests an allocated VDE-SAT transfer carrying a serialized observation. The satellite validates it and sends it over a modeled two-second ground feed. A UDP adapter hands it to the BPv7 relay. A positive control delivered one observation. Closing the ground contact or shortening the record lifetime left shore with none, despite one local admission in each case.

With [two passes](../../vdes/constellation/TWO-PASS.md), the same vessel generated records at 64 and 184 s. Both satellites completed their allocated transfers. Shore received them at 110.001 and 230.001 s. Removing the second ground contact reduced shore delivery from two records to one. The second record was still buffered when the run ended at 240 s. These are separate transfers across a service gap.

The [schedule generator](../../vdes/constellation/ORBIT-GENERATOR.md) now evaluates every sampled pass, chooses a satellite per complete minute and merges adjacent selections. It can rank by elevation, remaining time, assumed capacity or assumed delay. Ground-link windows can be supplied separately. A generated four-satellite, one-hour schedule delivered one observation in INET. The empty-contact control delivered none. An optional SGP4 orbit check reproduced the reference radius and vertical component from INET's satellite mobility fixture within 1 cm at its reference epoch. That check does not establish real orbit prediction accuracy.

## 2. Follow each observation to shore

I attached a passive recorder to the [observatory network](../SmartOceanObservatory.ned). Each event preserves the source identifier, sequence number, creation time and payload. The [analyzer](../observatory.py) compares the full serialized bytes and reconciles trace counts with independent module totals. Only an accepted record at the final sink counts as a receipt. A repeated identity with different bytes fails the check.

![All six observations, ordered by generation, showing the different time spent before and after submission to the relay](timeline.svg)

*Figure 2. One row per source and sequence number. The shaded interval starts when the ground contact opens at 110 s. The view ends at 117 s, after all six receipts. The underwater interval is shorter than 0.2 s in each row.*

| Time (s) | What happened to sensor 42, sequence 0 |
|---:|---|
| 64.000000 | The sensor generated the observation. |
| 64.000776 | The buoy admitted it and requested satellite service. Coastal UDP was unavailable until 65 s. |
| 94.420662 | The satellite application received the observation. |
| 96.420669 | The ground relay submitted it to its local bundle agent. Five newer observations were already ahead of it. |
| 115.001012 | Shore received it, about 51.0 s after generation. |

These times apply to the prescribed schedule. The local transducers use a Cartesian scene. The satellite radio uses Earth-fixed coordinates, coupled to the buoy through application service gates. The coastal UDP alternative is a wired control. A separate [four-service experiment](../../maritimegatewayvde/unified/) exercises terrestrial VDE as well.

## 3. Break one part of the path at a time

![Stacked counts showing where each of six observations was last seen across eight matched scenarios](outcomes.svg)

*Figure 3. All eight runs generated the same six identities. Each bar separates failures before buoy admission from failures after admission. The counts come from one deterministic run per configuration.*

| Change | Shore | Explanation |
|---|---:|---|
| Reference | 6/6 | One satellite delivery and five coastal deliveries shared a ground contact from 110 to 160 s. |
| Waves | 5/6 | The suspended transducer pitched outside its 20° field of view during the first optical send. |
| Waves with fallback | 6/6 | A geometry check at the send decision redirected the first observation to acoustic. It reached the buoy at 64.184 s. |
| Coastal outage | 1/6 | Four records expired in the buoy queue. Of two satellite submissions, one succeeded and one was interrupted. |
| Extra ground contact | 6/6 | Five observations reached shore from 80.001 to 84.001 s. The satellite record still arrived at 115.001 s. |
| Two-second ground contact | 2/6 | One-second pacing permitted two submissions before the window closed. |
| Late ground contact | 4/6 | The contact began at 218 s. The first two observations had already reached their 150 s age limit. |
| Missed ground contact | 0/6 | The ground contact ended before the first observation was generated. |

The **fallback cost 1.9 J** in the paired wave runs, from 68.9 to 70.8 J across the sensor, buoy and AUV radio batteries. The change restored one observation. This is a 240 s scenario total, including idle consumption. Battery updates are recorded in 0.05 J steps. It excludes propulsion and the shore and satellite equipment. The wave scenario also changes the AUV current, so use the two wave runs for this energy comparison.

## 4. Measure freshness independently of delivery

Age of information is the time since creation of the newest observation already received from a source. If a reading created at 74 s reaches shore at 83 s, its age is 9 s. An older reading that arrives later cannot make the receiver's knowledge older.

![Sensor information age at shore for the normal schedule and an additional earlier contact](freshness.svg)

*Figure 4. Sensor 42 only. The line begins at its first receipt. Points mark arrivals. Both runs converge once shore has the 74 s observation. The 64 s record arriving at 115 s does not reset age.*

The additional ground contact moved first receipt from **111.001 to 81.001 s**. The ground relay also made eleven transmissions instead of six. Its bundle store retains submitted copies. On the next contact it sent five bundles again, and the receiving bundle agent discarded those repeats before the application saw them.

To isolate the cost of splitting a contact, I gave each schedule **12 seconds of planned service**. One opened from 110 to 122 s. The other opened from 80 to 86 s and again from 110 to 116 s. I delayed every opening by the same amount while leaving closing times fixed. The same six records entered both runs in each pair.

![Single and split ground windows under seven opening delays, comparing unique records with total transmissions](contacts.svg)

*Figure 5. Each mark is one simulation. Panel A counts distinct records at shore. Panel B includes repeated transmissions. The delays are sensitivity tests, with no assumed probability distribution.*

A one-second delay left five transmission opportunities per short window. Both windows sent the same five coastal records. The satellite observation never reached shore. The single window delivered all six even with a six-second delay. **Choose the split schedule when an early update matters most and openings are reliable.** This result depends on the one-second pacing, retention policy and traffic order in this experiment.

## 5. Test depletion, urgent copies and feedback

- **Battery depletion.** Starting the sensor with 7 J let it generate two observations before shutdown. Shore received all five records actually generated across both sources. A sixth scheduled reading never existed. Counting only delivered fractions would hide that loss of coverage.
- **Anomaly reporting.** Seven synthetic temperature samples produced four sensor messages after the 1 °C change filter. With three AUV messages, shore received seven distinct records.
- **Extra copies.** Sending one additional acoustic copy of each optical record caused eleven buoy admissions. Satellite duplicate protection removed one copy. Shore recognized three further repeats and still delivered seven unique records. Energy increased from 63.0 to 64.9 J. This run gives no reason to enable replication for routine traffic.
- **Feedback between runs.** Five of five coastal submissions and two of three satellite submissions reached shore in the two training runs. Adding one success and one failure to each sample gives configured probabilities of 0.857 and 0.600. Mean observed handoff-to-shore times among successes were 40.61 and 48.50 s. With both services open the adaptive policy chose coastal UDP for all six records. These small, deliberately different workloads illustrate how to transfer measured outcomes into a new run. They cannot establish a general ranking of services.

## 6. Check the companion models

The [four-service gateway](../../maritimegatewayvde/unified/README.md) considers the same queued record for direct UDP, terrestrial VDE, satellite VDE and local BPv7 admission. I opened the four services in turn to verify the path of each record independently. The fourth overtook the third.

![Four gateway handoffs, one per service, with crossing arrows showing the reversal of records 2 and 3](services.svg)

*Figure 6. Each column is ordered by its own clock readings. Times are rounded to milliseconds. The local bundle agent accepted record 3 near 72 s. Its shore consumer received it at 82 s, about 14.4 s before the satellite record. The icons identify equipment on each path.*

The optional freshness scheduler favors the largest advance in generation time since a local handoff, with periodic first-in, first-out service. In one five-record queue it selected sequences 3, 0, 4, 1, 2. That estimate can diverge from actual shore freshness because services differ in delay and reliability.

### Collect other nodes' records

The original swarm example generated observations onboard the vehicle. To test carriage, I moved generation to two seabed sensors and checked the bytes at pickup, offload and shore. Each vehicle now has to keep another node's observation until its offload window. The [mission planner](../../maritimeswarm/mission_planner.py) assigns trips before simulation using travel time, energy and charging constraints.

![Two collectors carry observations for 5.42 and 7.42 seconds before offload](collection.svg)

*Figure 7. The blue interval begins at pickup. The green interval begins at bundle submission. The shaded region starts when the ground contact opens. All times are in seconds.*

Disabling depot charging increased net battery draw from 4.50 to 34.50 J on the west vehicle and from 4.51 to 46.51 J on the east vehicle. Both records still arrived. The constant propulsion load and charging power are scenario assumptions. A longer mission would need to test whether a vehicle can finish the next trip.

| Experiment | Observation | Boundary |
|---|---|---|
| [Acoustic access and ranging](../access/README.md) | With three synchronized sources, unscheduled access delivered 0/9 and T-Lohi delivered 9/9. Separating ranging from data by a measured receiver guard restored 3/3 in the shared-medium case. | Access selection uses a pilot run. A 10 s ranging schedule left 1.984 s of separation in the tested geometry. |
| [Localization outage](../../underwaterrouting/adaptive/README.md) | Holding arrivals until a valid depth estimate returned raised delivery from 2/4 to 4/4. Both policies delivered 0/4 with a 1% synthetic clock error. | No usable position fix arrived during that 10 s clock-error run. Holding cannot create one. |
| [Moving collectors](../../maritimeswarm/doc/index.rst) | Two AUVs collected distinct observations, offloaded at 10.1 and 14.1 s, and shore received them at 16.001 and 16.501 s. | Missions are computed offline. The missed-window case retained one observation and delivered the other. |
| [Satellite AIS](../../ais/space/doc/index.rst) | The satellite decoded 0/12 overlapping reports and 12/12 after separating slots. Coastal receivers together already held all twelve unique reports. | The ships were 222 km apart. Fusion uses simulation identifiers and immediate access to the feeds. |
| [AIS and VDES coexistence](../../vdes/aiscoexistence/omnetpp.ini) | At the receiving ship, sharing equipment reduced reception from 6/6 to 5/6. With 40 additional vessels, isolation raised reception from 157 to 158 of 249. | Isolation removes a local overlap. It cannot resolve other vessels colliding on the same channel. |
| [JANUS wake experiment](../../janus/doc/wake.rst) | A 7 s wake interval allowed delivery at 0.705 J. A missed wake used 0.012 J and delivered nothing. | Three baseline frames represent a private marker, reservation and two-byte follow-up. Radio hardware remains listening. |
| [Environment replay](../../acousticchannels/environment/README.md) | The synthetic input produced a validated mobile channel dataset with direct and reflected arrivals, optical availability and summed noise. | Straight image rays and supplied sound speeds. Noise is diagnostic. Use the existing BELLHOP workflow for refracted paths. |
| [Modem qualification](../../acousticmodems/calibration/README.md) | The screened inventory allows at most 32 independent holdout groups. The planned accuracy requires at least 240 per bin. | No field-calibrated packet error profile was fitted. Additional packets in the same recording cycle cannot supply independent groups. |

## 7. Compare access under matched traffic

I ran ALOHA and carrier sense multiple access (CSMA) with the same per-sensor departure times and payload sizes in each pair. Each sensor sent ten 48-byte datagrams over a 60 s run. The two configurations alternated execution order. Unlike the synchronized three-source experiment above, the first transmissions here have random phases.

![Paired buoy delivery rates for four and eight sensors using the same seeds](paired.svg)

*Figure 8. Every row compares two runs. A ring around a diamond indicates equal delivery. At eight sensors, CSMA delivered more datagrams in each of the three pairs.*

| Sensors | Packets offered per run | Mean CSMA gain | 95% paired Student interval |
|---:|---:|---:|---:|
| 4 | 40 | +16.7 points | −55.0 to +88.4 points |
| 8 | 80 | +55.8 points | +25.2 to +86.5 points |

These are percentage-point differences in delivery at the buoy, with seed sets 0, 1 and 2 as the three independent pairs. With so few pairs the intervals are sensitive to individual outcomes. For example, the entire four-sensor gain came from seed 0. Use more repetitions before selecting a protocol for another workload.

I also doubled the vessel and satellite populations in separate runs. Each row is a single process including startup, NED loading and result writing. The event counts grew in both cases. The small reversal in satellite elapsed time is too small to interpret from a single pair.

| Workload | Simulated time | Final event number | Elapsed time | Peak memory |
|---|---:|---:|---:|---:|
| 4 vessels | 100 s | 1,383 | 0.456 s | 123,344 KiB |
| 8 vessels | 100 s | 3,460 | 0.553 s | 123,832 KiB |
| 4 satellites | 240 s | 10,422 | 0.578 s | 124,420 KiB |
| 8 satellites | 240 s | 20,230 | 0.554 s | 124,828 KiB |

## 8. Review and verify the changes

The release studies completed **119 simulations**. The combined run covered 12 tutorial cases, 14 integration cases, 63 extension cases, 12 paired access cases and four scaling cases. I then ran 14 contact-delay cases. The separate two-pass checks above are outside this count.

The native maritime selection passed all **342 test files** in release mode, covering 30 unit, 80 module and 232 protocol files. A file can exercise several configurations. The Python suite passed 265 tests, including all 12 AIS co-simulation cases. The geographic bathymetry test passed separately with Rasterio and pyproj, as did five live AIS loopback tests including multipart decoding. Two solver integration tests remain unverified because the qualified BELLHOP executable was unavailable.

Review exposed two cases where a plausible total could hide a model error.

- A stale depth estimate could keep a full queue occupied until the forwarding timer fired. The [routing fixture](../../../tests/protocol/underwaterrouting/adaptive-live-dbr.md) now exercises an arrival between the error limit and that timer. Releasing the stale entry allowed the fresh record through.
- The buoy's pitch changed while its reported angular velocity stayed zero. The [motion fixture](../../../tests/module/OceanCurrentMobility_1.md) checks an antenna one metre from the centre. At startup, the centre rose at 0.589 m/s and the antenna at 0.178 m/s. The difference comes from rotation.

Both fixtures passed in release and debug. I also checked the [gateway refactor](../../../tests/protocol/maritime/marine-unified-gateway.md) against the earlier implementation. All nine scenarios produced identical observation logs after moving the optional satellite service out of the gateway inheritance chain.

Finally I tested the report in Firefox. Its embedded trace opens just after the first shore receipt. The replay accepted all 13 case files and exported a configuration that the simulator could run. I extended the analyzer to accept that fully qualified network name and compare each first receipt against the sink's delay vector. This catches a wrong capture file even when the totals agree but the receipt times differ.

## 9. Reproduce the results

Use the branch checkout with the matching INET libraries, OMNeT++ and Python environment. Run from the repository root. Each output directory must be new.

```sh
source "$HOME/omnetpp/setenv" -q
source ./setenv -q
out=$(mktemp -d)
python3 tests/maritime/maritime.py tutorial integration extensions benchmark scale \
  --sizes 4 8 --pairs 3 --output "$out/release"
python3 tests/maritime/maritime.py contacts --output "$out/contacts"
cd showcases/maritimecapstone
python3 observatory.py --run --mode debug "$out/debug"
python3 report/figures.py "$out/release/observatory" --suite "$out/release" --contacts "$out/contacts"
python3 report/render.py "$out/release/observatory/Observatory.json"
```

The figures use Matplotlib. The HTML renderer uses Python-Markdown. To run just the observatory, use `python3 observatory.py --run "$out/reference"` in the capstone directory. Open [the replay](../replay.html) in a browser and select `Observatory.json` from that directory. Scrub to 110.5 s to see the first receipt. Select sensor 42, sequence 0 and follow it to 115.001 s. The replay reconstructs local movement from the scenario parameters. The time series for observations, battery levels and active satellite are recorded simulation results.

The reference runs use Cmdenv, seed set 0, run 0, 240 simulated seconds and nanosecond time resolution. All thirteen observatory JSON summaries matched across release and debug, including the recorder events, battery samples and active satellite changes. The 3D control checks those same trajectories with visualization enabled in Cmdenv. It does not test the appearance of an interactive Qtenv scene.

See the [maritime regression runner](../../../tests/maritime/README.md) for additional suites and the [model inventory](../../../plan/pending/maritime-inventory.md) for supporting evidence.
