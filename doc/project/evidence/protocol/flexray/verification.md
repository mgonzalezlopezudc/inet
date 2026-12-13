# FlexRay release verification

> **Kind:** measurement · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [FlexRay protocol checks](checks.md), [FlexRay model timing](../../model/flexray/notes.md)

The verified profile uses FlexRay Consortium v3.0.1 at a nominal 10 Mbit/s with distributed TT-D timing, independent A/B channels and passive buses or one active star per channel. The fixtures use synthetic traffic and clocks. They exercise wire events, host indications and controller timing. The PCTS10 adaptations omit test-bench electrical observations such as `TxEN`, differential voltage and transceiver pin timing. [Standards profile](standards.md)

## Behavioral checks

OMNeT++ 6.4.0aipre2 and the workflow-pinned `opp_repl` revision `6f4ea05fb94e89024957cde7ff9fb77c03843243` ran the debug checks. The protocol cases used run 0 and seed 0. Each fixture supplies its topology, configuration, stimulus, time limit and asserted result. Unit tests check deterministic arithmetic and data vectors. The counts below are `.test` files.

| Check | Verdict | Executed evidence and PCTS10 source |
| --- | --- | --- |
| W1 transmission tracking | 1 module test passed | The [WireJunction test](../../../../../tests/module/WireJunctionTransmissionTracking_1.test) failed on the parent at 4 µs when its second transmission retained a stale record. With W1, 102 completed sends leave bounded tracking, and two shortening updates retain identity, including one at the finish boundary. |
| F1 frame codec | 1 unit test passed | The [frame codec test](../../../../../tests/unit/FlexRayFrameCodec_1.test) checks five PCTS10 §2.7.5 frame and CRC cases on both channels. The serializer round-trip results are listed below. |
| C2 static communication | 6 protocol and 1 module test passed | The [static communication fixtures](../../../../../tests/protocol/flexray/static-communication.md) cover assembly, action points, null frames, redundant copies, validation and provisioned CRCs. The [configuration test](../../../../../tests/module/FlexRayInvalidConfiguration_1.test) checks rejection of unsupported values. The CRC stimulus adapts PCTS10 §2.7.5. |
| C3 dynamic communication | 10 protocol tests passed | The [dynamic communication fixtures](../../../../../tests/protocol/flexray/dynamic-communication.md) cover independent progression, the segment offset, cycle wrap, last minislot, validation, noise recovery, retry and the DTS deadline. The overrun case adapts PCTS10 §2.7.4. |
| C4 clock synchronization | 6 protocol and 1 unit test passed | The [clock synchronization fixtures](../../../../../tests/protocol/flexray/clock-synchronization.md) check rate pairs, offset, drift, content errors and missing or out-of-range terms. They draw on PCTS10 §§2.4.1.1, 2.4.1.1.1.13 and 2.4.1.2. The three-oscillator fixture measured a 0.227008 µs spread across cycles 16–31. |
| C5 wakeup | 3 protocol tests passed | The [wakeup fixtures](../../../../../tests/protocol/flexray/wakeup.md) check selected-channel signaling, return to READY, pre-payload header notification, collision classification, blanking and the detector window. These adapt PCTS10 §§2.5.1–2.5.4, 2.5.16 and 2.5.23. |
| C6 TT-D startup | 7 protocol tests passed | The [startup fixtures](../../../../../tests/protocol/flexray/ttd-startup.md) check coldstart, abort, retry, channel selection, identity counts, late integration and lifecycle restart. They use scenarios from PCTS10 §§2.6.2.5, 2.6.3.2 and 2.7.4.8. |
| C7 active star | 5 protocol tests passed | The [active-star fixtures](../../../../../tests/protocol/flexray/active-star.md) check branch delay and isolation, contention, shortening, wakeup and mixed-topology startup. The star timing inputs come from EPL10 §§9.3.5–9.3.6. |
| C8 examples | 6 simulation runs passed | The [example results](../../model/flexray/results.md) report one seed-0 run per mode and topology. All three topologies woke their peers, completed TT-D integration and delivered static and dynamic payloads. The largest measured 16-cycle phase spread was 0.255996 µs against the 3 µs threshold. |

From the INET root after building the debug library, run the focused suites as follows.

```sh
opp_run_protocol_tests --load . -p inet -m debug --no-build \
  -w '^tests/protocol/flexray$' -f 'FlexRay.*\.test$'
opp_run_unit_tests --load . -p inet -m debug --no-build \
  -f 'FlexRay(ClockCorrection|FrameCodec)_1\.test$'
opp_run_module_tests --load . -p inet -m debug --no-build \
  -f '(FlexRayInvalidConfiguration_1|WireJunctionTransmissionTracking_1)\.test$'
./bin/inet_run_serializer_tests --load "$PWD" -p inet -m debug \
  -f '^serializer_chunk_roundtrip\.test$' --keep-output all
```

The serializer suite's only failure was the missing filler for `Ieee80211RadiotapHeader`, reproduced on F1's parent and with FlexRay disabled. Each of those runs passed 278 of 279 cases. The enabled build passed 280 of 281 cases, including both new FlexRay chunks.

## Feature configurations

The same model source built in debug and release in three isolated configurations. Each build generated its own feature exclusions and makefiles. The `FlexRay`-only build also enabled the two declared dependencies, `Clock` and `PhysicalLayerWiredCommon`.

| Features | Debug build and NED load | Release build and NED load |
| --- | --- | --- |
| `FlexRay`, `FlexRayExamples`, `FlexRayTests` enabled | Built and ran the three examples | Built and ran the three examples |
| `FlexRay` disabled with its dependents | Built and ran TenBaseT1S `Multidrop`, run 0, for 1 ms | Built and ran the same configuration |
| `FlexRay` and its dependencies enabled | Built and ran a bare two-node network for 1 µs | Built and ran the same network |

To configure the separate checkouts, run `opp_featuretool disable -f FlexRay` in the feature-off checkout and `opp_featuretool disable -f all` followed by `opp_featuretool enable -r FlexRay` in the minimal checkout. Run `make makefiles`, `make MODE=debug` and `make MODE=release` in each. Supply `-u Cmdenv -f multidrop.ini -c Multidrop -r 0 --sim-time-limit=1ms` to the off build's launcher from `examples/ethernet/TenBaseT1S`. The minimal NED smoke network connects `node[0].channelA` and `node[1].channelA` through a `FlexRayWire`. Both modules are `FlexRayNode` instances with `configurationModule = "^.configuration"`, where `configuration` is a `FlexRayClusterConfiguration` containing `<cluster><node name='node[0]' channels='A'/><node name='node[1]' channels='A'/></cluster>`. Run the smoke file with `inet --debug -n . -u Cmdenv -r 0` and `inet --release -n . -u Cmdenv -r 0`.

## Shared wired regression

The debug `WireJunctionTransmissionTracking_1.test` also passed with FlexRay off. The three stored fingerprint ingredients for TenBaseT1S `Multidrop` passed on W1 and with FlexRay off. The full direct-use selection comes from `opp_show_test_map src/inet/physicallayer/wired/common/WireJunction.cc --map <map> --tests`. The map is for `908c7f07c5`, four commits before the plan base. The automated change selector widened the scope because W1 adds a C++ include. The direct-use selection targets the 91 stored ingredients from the 35 simulations that executed `WireJunction.cc` in that map. [GitHub Actions map](https://github.com/inet-framework/inet/actions/runs/47514401012)

In each debug feature configuration, all 89 available ingredients passed across 34 simulations, with identical selection keys. The two VoipStreamLargeNet ingredients require optional FFmpeg development libraries and were unavailable locally. The selection used the stored run numbers, ingredients and simulation limits. For example, `Scale40Plca` ran at run 0 for 2 s and matched all three stored ingredients. The fingerprint store was left intact.

## Source and documentation checks

The changed packages passed scoped architecture and naming checks. The series passed include resolution, parameter declaration, NED/MSG naming, source seals, commit classification and release-note format checks. Firefox rendered the seven plan and fixture diagrams, and the FlexRay documentation links resolved with the pinned local standards collection. The repository-wide architecture and link checks reported existing findings outside the FlexRay paths. The optional C++ lint invocation could not start because `clang-tidy` was unavailable.

Raw build logs, test reports, the direct-use selection and the example vectors were saved under `/tmp/inet-flexray-verification` during implementation. The unit and protocol case paths, fixture inputs and assertions are preserved in the repository.

## Extension verification on `inet-automotive`

The OMNeT++ 6.5 debug run uses the 20 FlexRay extension commits through `f8f1ed4d7f`, the merge at `dff1f47123`, and the registered signal payload types. Before registration, the default showcase runs stopped when OMNeT++ resolved `applicationEvent` or `bufferEvent`. All 21 study runs completed with normal signal checking. Four application, buffer and wire TSV files from `ChannelAFault` and `RedundantABFault` matched the pre-fix runs with signal checking disabled byte for byte. [Measured results](../../model/flexray/results.md)

The debug suites passed 57 protocol files under `tests/protocol/flexray/`, 10 FlexRay module files and three FlexRay unit files. All 10 Python analyzer tests passed. `FlexRayMultiStreamTraffic_1.test` verifies the G4 real-startup fixture. The three showcase studies use run 0 and seed set 0.

```sh
opp_run_protocol_tests --load . -p inet -m debug --no-build -f '/flexray/[^/]+\.test$'
opp_run_module_tests --load . -p inet -m debug --no-build -f '/FlexRay[^/]*\.test$'
opp_run_unit_tests --load . -p inet -m debug --no-build -f '/FlexRay[^/]*\.test$'
python3 -m unittest discover -s showcases/flexray/tests -p 'test_*.py'
```

For G6, record event logs for `FrequencyStep` and `TemporaryFrequencyStep`. For the target ECU's channel A PHY, use each transmit start and receive arrival with the associated event-log transmission or remaining duration. The recorded intervals clear both 107.034 ms and 127.034 ms. The dependability and workload analyzers use the committed experiment definitions to check G7a and G7b. Run the analyzers with `python3 showcases/flexray/analyze.py <study> --results <results-root> --output <figure-dir>`, where each study has its own vector and recorder output directory.

### Extension feature matrix

| OMNeT++ 6.5 profile | Debug | Release |
| --- | --- | --- |
| FlexRay, examples, showcases and tests enabled | Built, ran all 21 extension showcase configurations and passed the FlexRay suites | Built and ran `RedundantABFault` with the same application, buffer and wire TSV records as debug |
| FlexRay and dependents disabled | Built and matched the TenBaseT1S control fingerprint | Built and matched the same control fingerprint |
| FlexRay and its declared dependencies enabled | Built and completed the bare two-node run for 1 µs | Built and completed the same run |

The enabled and disabled profiles differed only in `FlexRay`, `FlexRayExamples`, `FlexRayShowcases` and `FlexRayTests`. The minimal build enabled `FlexRay`, `Clock` and `PhysicalLayerWiredCommon`. Its debug library contains the buffer event and excludes the application and recorder classes.

The fingerprint store and coverage map at `85d4967382fe` contain no FlexRay entries for the changed implementation paths. TenBaseT1S `Multidrop` ran with run 0 for 1 ms and matched `51f2-7a07/tplx` with FlexRay enabled and disabled in both build modes. This OMNeT++ installation rejected the two other stored ingredient strings, `~tND` and `~tNl`. The checked-in expectations remain unchanged.
