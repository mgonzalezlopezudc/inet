# LIN unconditional frame checks

The branch previously lacked a LIN bus. [LinUnconditional.test](LinUnconditional.test) exercises the new master, two publishers and a passive monitor using direct connections. The [LIN 2.2A Protocol Specification §§2.3.1–2.3.3](https://community.nxp.com/pwmxy87654/attachments/pwmxy87654/16-bit/18786/3/LIN_Specification_Package_2.2A.pdf#page=31) supplies the identifier parity, checksum, nominal bit counts and single-publisher rule.

The first slot starts at time zero with protected identifier `92` (hex). The second starts at 10 ms with `A3`. Run 0 checks the bytes `55 92 10 F5 67` and `55 A3 4A 55 93 E5 43` at the monitor. The expected completion times add 34 header bits and 30 or 50 response bits at 19,200 bit/s to the slot start. The test rounds the two intervals separately to simulation time precision.

Run 1 suppresses the first response and checks the missing-response indication. Run 2 flips a checksum bit and checks the invalid-response indication. Both require silence at the monitor throughout the failed slot, from zero to 10 ms, and check that the second slot starts on time and delivers intact data. The [nominal slot diagram](../../../examples/automotive/lin/README.md#figure-1-first-two-nominal-slots) shows the timing. The example's `Corrupt` configuration targets the mirror, while the test faults the door to verify that the mirror slot still succeeds.

Run from the checkout root with a debug library and `Lin` enabled.

```sh
opp_run_protocol_tests --load ./inet.opp -p inet -m debug -w '^tests/protocol/lin$' -f 'LinUnconditional\.test$'
```

These are deterministic tests of the nominal unconditional profile. They do not measure electrical timing tolerances or controller interoperability.
