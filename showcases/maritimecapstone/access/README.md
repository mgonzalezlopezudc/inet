# Choose acoustic access and protect ranging exchanges

The separate [online access experiment](ONLINE.md) switches between two
acoustic interfaces during one INET run. Its feedback is an ideal local
signal and the study includes fixed-interface controls.

Use the previous deployment's delivery ratio to choose a MAC for the next run. Check whether a shared acoustic channel leaves enough time to range and forward data. The experiments extend [the capstone configurations](../omnetpp.ini) without changing their defaults.

With the OMNeT++ and INET environments loaded, run these commands from this directory. Use a new output directory for each invocation.

```sh
python3 -m unittest -v
python3 accessstudy.py /tmp/access-release
python3 accessstudy.py /tmp/access-debug --mode debug
```

Each command invoking the study runs nine simulations. Each run produces a log, scalar file and vectors in a separate directory. The report in `summary.json` includes the seeds and counts. The Python tests check the decision threshold and propagation arithmetic. The runner also checks guarded delivery, receiver timing and two negative controls.

## Choose a MAC between runs

For one or three active sources, the first 60 s simulation measures unique observations at the buoy divided by source submissions using an unscheduled AckingMac. If this ratio falls below `--target` (0.9 by default), the next simulation uses T-Lohi's reservation tones. Otherwise it keeps the unscheduled MAC. The comparison runs the other MAC on the same second seed. All nodes change together at the run boundary. The threshold is an experiment choice. The procedure does not exchange feedback packets or switch a running interface.

Both profiles use 26 kbit/s data at 25 kHz with 2 kHz bandwidth and a 120 B MAC MTU. T-Lohi also uses its pilot channel. Each active source offers one record at 1, 7 and 13 s. Seed 0 was the pilot. Seed 1 was used for both selected and comparison runs.

| Active sources | Pilot received / offered | Selected MAC | Selected received / offered | Alternative received / offered |
| --- | --- | --- | --- | --- |
| 1 | 3/3 | Unscheduled | 3/3 | 3/3 |
| 3 | 0/9 | T-Lohi | 9/9 | 0/9 |

These deterministic workloads test the decision under simultaneous transmissions. They do not establish the best threshold or a statistical performance advantage in other workloads.

## Protect sequential acoustic ranging

The original localization configuration has distinct ranging and data media. Here the four anchors, the relay's ranging radio and all data radios share the same 11.52 kHz channel. The three HH-VBF offers start at 35, 45 and 55 s. Each run ends at 64 s. The synthetic position estimate may live for 65 s to allow the four sequential measurements to accumulate. The approach assumes fixed geometry throughout that interval.

The guard experiment gives the ranging endpoint 10 s between completion of one exchange and initiation of the next. FAMA can defer while it hears undecoded carrier activity. The guard allows that deferral to expire, then leaves room for both data hops. These are broadcast frames on FAMA contention slots.

| Configuration | Inter-anchor gap | Data transmissions | Unique at buoy | Minimum separation at an intended receiver |
| --- | --- | --- | --- | --- |
| RangingShared | 10 ms | 0 | 0/3 | No data transmission |
| RangingOverlap | 9 s | 5 | 1/3 | 15.524310 ms overlap |
| RangingGuarded | 10 s | 6 | 3/3 | 1.984475690 s clear |

In the 9 s case a relay transmission lasts until 48.512500000 s and the co-located ranging transmitter starts at 48.496975690 s. The check uses actual transmission-state intervals, translates each to each intended receiver using the configured positions and sound speed, and compares half-open arrival intervals there. For example, a 60 m path introduces 40 ms of propagation at 1500 m/s. Comparing departure times alone could miss a collision at the destination.

The guarded configuration requires at least 100 ms of separation, a synthetic engineering margin. It also checks that all 12 ranging and 6 data arrivals match receiving-state intervals on the intended radios. A receiving-state interval alone does not establish a successful decode. The three delivered observations give a separate application-level check. The dense case can end during an ongoing exchange. Do not treat the number of unmatched intervals in that run as a loss count.

The results above matched in debug and release. This fixed schedule requires requalification for different coordinates, motion, channel models, payload sizes, ranging order or timer settings.
