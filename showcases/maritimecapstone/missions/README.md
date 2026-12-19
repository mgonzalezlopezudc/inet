# Maritime missions

[Follow-up experiments, the reef peak and the global coverage atlas](../expedition/README.md)

[Illustrated report](index.html) · [Print edition](report.pdf) · [Interactive comparison](compare.html) · [Model evidence](maturity.html) · [All 75 proposals](ROADMAP.md)

**Six of eight interventions increased the number of unique observations at
shore.** One brought the first alarm forward by 45 s. Another saved 3.70 J
while missing the temperature peak by 0.2 °C. These are paired, synthetic
communications exercises at seed 0. The comparison opens with the two
storm runs and works offline.

![The two underwater sources share a gateway, two onward services and a scheduled relay](../report/path.svg)

The diagram shows the original observatory. Contact times change between
mission pairs. The autonomous underwater vehicle (AUV) always sends by sound.
The sensor can also send by light.

## From an observation to a decision

The first observatory delivered all six readings. Its first seabed update
appeared at simulation time 111 s. An additional contact moved that update
forward by 30 s and caused five repeat transmissions. I used that result to
choose where to test feedback during a mission.

I reviewed the [observatory control runs](../report/README.md), traced the
four-service gateway and checked the existing bundle delivery reports.
The gateway can already rank services using configured estimates. The
relay can already receive status reports. Only a matching shore receipt
establishes that a particular record arrived.

## Changes and checks

| Work | Decision to test |
|---|---|
| M01, M02, M47 | Use matched receipts to retire delivered copies and update route scores. Keep unconfirmed records eligible until their deadlines. |
| M03–M06, M08–M22 | Exercise access, clocks, localization, switching energy, environmental loss and modem assumptions under controlled changes. |
| M07, M32–M40 | Interrupt collection, issue commands and recover a survey without losing vehicle or observation identity. |
| M23–M31, M65 | Separate predicted visibility, allocation, onboard forwarding and actual sink receipt. |
| M41–M46 | Check scheduled capacity, expiry, information value, persistence and recovery from missing transmissions. |
| M48–M56 | Use recorded evidence for replay, explain physical assumptions and export reproducible experiments. |
| M57–M64 | Compare missions under matched traffic and environmental conditions. |
| M66–M75 | Check workload identity, uncertainty, reproducibility, independent controls and model maturity. |

The network experiments use the working tree based on `8ae480ada3`. Existing configurations remain controls. Each study identifies its evidence source and distinguishes packet simulation, analytical experiments and external measurements.

## What changed in the network

I traced the first alarm from generation through local handoff, bundle
storage and shore receipt. Three interventions act at different points.

* **At the relay**, a matching delivery report retired the retained copy.
  Five reverse transmissions removed five repeat data transmissions.
  The return path therefore matters even when the data delivery ratio is unchanged.
* **At the gateway**, I shortened the confirmation budget from 30 s to
  1 s. The first bundle then timed out for scoring purposes and four
  later records took UDP. All five reached shore, including the late bundle.
* **At the receiver**, I separated energy depletion from startup delay.
  The slow decoder missed the announcement. The smaller battery powered
  the announcement but ran out before the follow-up.

In the first mission runs, I kept the same noise pulse in both storm
cases. Checking optical alignment recovered one seabed reading. The vehicle
still lost its transmission at 71 s. For the reef, I compared which samples
were offered before interpreting the receipt counts. Filtering sent four
of seven temperature samples. It dropped the 16.5 °C peak at 70 s. The
largest value reaching shore was 16.3 °C, the reading taken at 69 s.

## Reproduce the pairs

From the INET checkout, load the OMNeT++ and INET environments. Build the
selected library first. The runner needs Python 3, the HTML report uses
Matplotlib through the shared diagram helpers, and the optional PDF uses
WeasyPrint 70.0 in the reference run.

```sh
source "$HOME/omnetpp/setenv" -q
source ./setenv -q
cd showcases/maritimecapstone/missions
out=$(mktemp -d)
python3 run.py --run "$out/release" --report "$out/report"
python3 run.py --run "$out/debug" --mode debug
cmp "$out/release/missions.json" "$out/debug/missions.json"
python3 run.py "$out/release" --report "$out/report" --pdf
```

Use the last command to regenerate the print edition without rerunning the
simulator. It requires the original CSV, scalar and vector files. The first
three pages use the checked mission results. The remaining pages describe
the companion experiments listed in the [feature guide](ROADMAP.md).
The [dashboard instructions](DASHBOARD.md) cover file import, scene editing
and loading a generated configuration back into the analyzer.

| Pair | Control | Intervention | Unique at shore | Local radio energy |
|---|---|---|---:|---:|
| Storm | Send on schedule | Check optical link | 4/6 → 5/6 | 68.60 → 70.35 J |
| Offshore | Use optical despite turbidity | Check power and fall back | 3/6 → 6/6 | 57.45 → 70.80 J |
| Tsunami | Wait until 110 s | Add a 65–66 s contact | 6/6 → 6/6 | 61.00 → 61.00 J |
| Port | Space transfers by 1 s | Reduce spacing to 0.5 s | 3/6 → 6/6 | 61.00 → 61.00 J |
| Rescue | Transmit each beacon once | Add acoustic copies | 4/6 → 6/6 | 65.15 → 70.55 J |
| Arctic | Open at 218 s | Open at 205 s | 4/6 → 6/6 | 61.00 → 61.00 J |
| Reef | Report all samples | Apply a 1 °C threshold | 10/10 → 7/7 | 66.70 → 63.00 J |
| Cable | 1 Hz Doppler tolerance | 20 Hz tolerance | 3/6 → 6/6 | 61.00 → 61.00 J |

Each column gives control then intervention. The denominator counts
observations generated by both sources. Energy sums depletion at the
sensor, vehicle and buoy over 240 s. It excludes the satellite and ground
infrastructure. The `Adaptive` suffix identifies the intervention in each
pair. Some interventions are static changes to an equipment assumption or
service schedule. The [INI](missions.ini) specifies which setting changes.

### Reading the evidence

1. I ran [the eight pairs](missions.ini) with signal checking enabled.
   The runner compares offered bytes and times. The reef exception matches
   the original sample indices and values after filtering.
2. I joined source and relay events to receipts, checked exclusive expiry,
   compared totals with independent scalars and checked first arrivals against
   the delay vector. The two builds produced identical dashboard JSON.
3. I reconstructed the constant-depth transect and buoy motion from
   parameters. The link margin subtracts the larger of receiver sensitivity
   and noise plus the reception threshold from estimated received power.
   It uses spreading, absorption, optional Doppler loss and the configured
   11.52 kHz carrier with 4.16 kHz bandwidth. Packet interference is excluded.
   In the storm pair OMNeT++ reports the inherited fixed noise power as
   unused because the scheduled noise component replaces the fixed model.
4. I checked the [native mission suite](../../../tests/maritime/README.md)
   and [research controls](../../../tests/maritime/research.md). I inspected
   the six PDF pages and tested the offline comparison in Firefox. The
   acoustic wave estimate at 66 s reaches the buoy after about 11.8 ms.
   The recorded application admits the packet after about 189.4 ms.

The model does not detect hazards, establish safe routes or represent
the named deployments geographically. It isolates specific communications
decisions. Use additional traffic, sea states and paired seeds before
interpreting performance differences outside these cases.

## Verification record

| Selection | What I checked | Result |
|---|---|---|
| Mission suite | Five battery, five ranging, eight feedback, five access, four gateway and sixteen paired configurations | 43 completed in each build. Five invalid configurations failed as expected in each build. |
| Focused native regressions | Six module and fifteen protocol test files covering JANUS, noise, ranging, depth forwarding, delivery reports and gateway service | All 21 files passed in release and debug builds. |
| Maritime catalogue | A representative configuration from each of 54 INIs | 53 ran for one second. The scheduled-observation control ran its full 40 s. All passed. |
| Python | Tests across 25 directories, including AIS co-simulation | 327 passed. Two real BELLHOP tests require the qualified executable. |
| Live AIS | Loopback, packet loss, shutdown, rejected configurations and the 130 s multipart case | Five passed in the separate live run. |
| Independent acoustic reference | SimPy and INET reception counts on 12 parameter combinations | All counts matched. Mean delays agreed within 0.365 ns over the ten combinations with arrivals. |
| Report and replay | Load all 16 runs, step through the 66 s transmission, compare reef maxima and inspect each figure | The offline JSON matches both builds. Firefox loaded eight figures across six sections. |

These selections overlap. For example, the mission checks include synthetic
calibration unit tests that also appear in the Python selection. The table
does not add the selections into a single test count. The two missing solver
checks and the lack of independent field recordings are separate limitations.
