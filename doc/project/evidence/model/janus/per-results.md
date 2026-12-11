# Synthetic JANUS packet error probability results

> **Kind:** measurement · **Status:** snapshot 2026-12-11 · **Seal:** none · **Owns:** — · **Stands on:** [JANUS PER protocol fixture](../../../../../tests/protocol/janus/JanusPerReception.test) and [fixture walkthrough](../../../../../tests/protocol/janus/per-reception.md)

The opt-in `JanusPerNode` uses the ordinary application, queue and JANUS MAC. Its radio pairs a baseline transmitter and a PER receiver with `AcousticPerMedium`. The transmitter validates the packet through the legacy JANUS transmitter path and adds an immutable simulation profile ID to the transmission object. The receiver checks the ID, JANUS protocol, length, band and phase timing before attempting the whole signal. The logical packet retains its original 64 bits and CRC.

The JANUS binding requires `acoustic-per-v2` metadata with explicit `preambleDurationSeconds`, `headerDurationSeconds` and `dataDurationSeconds` fields. The supported baseline has 0.2 s, 0 s and 0.9 s respectively at 11,520 Hz center frequency and 4,160 Hz bandwidth. The two length fields both describe 64 logical bits. The phased metadata uses no bitrate field. The model requires a separate CSV table, `conditional-on-attempt` conditioning and a whole-signal statistic in dB. The existing generic `acoustic-per-v1` profile retains its bitrate-derived timing.

## Executed fixtures

`opp_test` returned PASS in both debug and release against the rebuilt integrated libraries for HEAD `f3c7037508` plus the working-tree changes. Each invocation ran the same seven `General` scenarios for 7 s of simulation time per scenario and seed set 42. The destination receiver used its own RNG stream. All cases checked rejection of early outcome queries, including an observer scheduled before the reception callback at the same timestamp.

| Case | Committed attempts | RNG draws | Table PER | Minimum SNIR (dB) | Destination app deliveries |
| --- | ---: | ---: | ---: | ---: | ---: |
| PER 0 | 1 | 0 | 0 | 27.131 | 1 |
| PER 1 | 1 | 0 | 1 | 27.131 | 0 |
| PER 0.5 | 1 | 1 | 0.5 | 27.131 | 1 |
| Profile mismatch | 0 | 0 | — | — | 0 |
| Half-duplex interruption | 0 | 0 | — | — | 0 |
| Clear channel | 1 | 0 | 0 | 27.131 | 1 |
| Late overlapping transmission | 1 | 0 | 1 | −22.378 | 0 |

The source started at 2.2 s and the wanted signal arrived at 2.3–3.4 s. The receiver reported those timestamps and the committed PER on the packet. Its `packetErrorRate` statistic agreed with the packet tag in every case with a committed outcome. The CRC-valid reservation suppressed the queued reply through 7 s at PER 0. At PER 1 the radio produced a bit-error frame, the MAC dropped it, and the same reply departed at 5.7 s. In the half-duplex case the destination's MAC transmitted an emergency baseline starting at 2.6 s. It received no completed frame from the interrupted attempt.

Five additional debug invocations exited with the expected model error. The `InvalidLength` and `InvalidProtocol` variants rejected a 63-bit packet and a 64-bit packet with the wrong protocol before signal departure. Scratch copies of the profile with a 0.3 s preamble, a 4,159 Hz bandwidth, or an added bitrate were rejected during initialization.

The generic PER table, receiver and invalid-length fixtures also passed in debug against the integrated library. These checks cover the preserved version 1 profile path.

## Reproduction

The fixture was built in `/tmp/inet-janus-per.0SjiW7` for debug and `/tmp/inet-janus-per-release.iyLpd1` for release. Start from the checkout with INET built in both modes. Use a fresh scratch directory for each mode.

```sh
source /home/miguel/omnetpp/setenv -q
inet_root="$PWD"
scratch="$(mktemp -d)"
cp tests/protocol/janus/JanusPerReception.test "$scratch/"
cd "$scratch"
mkdir work
opp_test gen JanusPerReception.test
opp_makemake -f --deep -o januspertest -I"$inet_root/src" -L"$inet_root/src" -lINET_dbg
make MODE=debug -j2
LD_LIBRARY_PATH="$inet_root/src" opp_test run -p "$scratch/januspertest_dbg" \
    JanusPerReception.test -a -n "$inet_root/src:." --
```

For release, use `-lINET`, `make MODE=release -j2` and executable `januspertest`. The generated `work/JanusPerReception/test.out` and `work/JanusPerReception/results/` contain the assertions and scalar records. The failed-invocation logs are in `/tmp/inet-janus-per-negative.RODbBQ`. From the extracted fixture folder, run the debug executable with `-u Cmdenv -c InvalidLength -r 0 -n "$inet_root/src:." --check-signals=true omnetpp.ini`, or substitute `InvalidProtocol`. To repeat an invalid metadata check, make the corresponding one-field edit to a copy of `primary.profile` and run `General`, run 0, in that scratch folder.

The version 1 control ran in `/tmp/inet-janus-per-c3-control.yTzsku` with the same debug build and runner commands. Pass `AcousticPerTable_1.test`, `AcousticPerReceiver_1.test` and `AcousticPerInvalidLength_1.test` in place of the JANUS fixture to both `opp_test` commands.

The tables are synthetic. These checks cover model behavior for the selected baseline, including an intentionally time-varying interference case. Empirical calibration, waveform performance and cargo reception remain outside this evidence.
