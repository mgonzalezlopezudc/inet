# Embedded SUMO session lifecycle

The test runs the basic two-car fixture twice through `SumoEmbeddedSession` in
one OMNeT++ process. Both openings must report time zero and a 100 ms step.
The first advance must return two vehicles at 100 ms, with `lead` at
`(20, 10, 0)` m and `follow` traveling at 2 m/s. These observations check
that reopening starts fresh traffic. [SumoEmbeddedSession.test](SumoEmbeddedSession.test) · [SUMO fixture](../../../showcases/mobility/sumo/basic/cars.sumocfg)

| When | What the test checks |
| --- | --- |
| Before opening embedded SUMO, immediately after opening and advancing, and after closing | There is no child process. The test queries the operating system with `waitpid` and expects `ECHILD`. |
| While embedded SUMO is open | Opening TraCI fails with the single-session diagnostic. |
| After the first sample in each embedded run | Setting `lead`'s route to the nonexistent edge `missing` produces an error naming the edge. |
| After embedded SUMO closes | TraCI opens successfully. While TraCI is open, opening embedded SUMO fails with the same diagnostic. |
| After closing TraCI | There is no remaining child, and the sequence can run again. |

The test then opens the signalized crossing fixture and advances it before
requesting phase 99. The command must report an invalid phase index. The test
closes the session and checks again that there is no child process.

The basic showcase compares vehicle and packet traces across backends.
[Basic showcase comparison](check-showcase.md) · [Run commands](README.md#running-the-checks)
