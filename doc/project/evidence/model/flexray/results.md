# FlexRay example results

> **Kind:** measurement · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [FlexRay model timing](notes.md), [FlexRay examples](../../../../../examples/flexray/README.md)

Each configuration ran once in debug and once in release on OMNeT++ 6.4.0aipre2, at run 0 and seed 0, for 240 ms with 1 fs resolution. The 75 exported vector series had identical sample times and values across the two build modes. Coldstart time is the interval from node 0's RUN command to the last ECU entering normal active. The phase spread is the maximum of the latest minus earliest start of the same cycle across the three ECUs. All nodes were active by cycle 8, so the 16-cycle measurement window is cycles 24–39.

| Configuration | Coldstart time (ms) | Maximum phase spread (µs) | First static start / delivery (ms) | First dynamic start / delivery (ms) |
| --- | ---: | ---: | --- | --- |
| PassiveBus | 50.045875 | 0.236968 | 52.119037 / 57.150385 | 65.034097 / 65.066125 |
| ActiveStar | 50.045850 | 0.236968 | 52.119037 / 57.150385 | 65.034097 / 65.066100 |
| MixedDualChannel | 50.045825 | 0.255996 | 63.119037 / 68.150385 | 76.025253 / 76.057075 |

All three spreads were below 3 µs. First delivery means the earliest host indication anywhere in the cluster. In the mixed configuration, both sleeping peers received B wakeup at 10.161316 ms. A wakeup reached them at 20.384263 and 20.384388 ms. Slot 87 started on B at 76.034097 ms and on A at 76.061094 ms because A carried the earlier slot 86. The integrating ECU received its first static frame at 73.150850 ms and its first B dynamic frame at 76.066075 ms.

The example runs used the commands in [README.md](../../../../../examples/flexray/README.md) with `--result-dir=<directory>`. The following export selects the vectors used above. Group the `cycleStarted` timestamps by vector value before taking the per-cycle spread. For data traffic, treat frame IDs 3–85 as static and IDs above 85 as dynamic in these schedules.

```sh
opp_scavetool export -F CSV-R \
  -f 'name =~ "cycleStarted:vector" OR name =~ "controllerState:vector" OR name =~ "runIssued:vector" OR name =~ "remoteWakeupChannel:vector" OR name =~ "wakeupCompletedChannel:vector" OR name =~ "frameTransmissionStarted:vector" OR name =~ "receivedOnA:vector" OR name =~ "receivedOnB:vector"' \
  -o selected.csv ./*.vec
```
