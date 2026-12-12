# Matched ALOHA and Slotted FAMA observations

> **Kind:** measurement · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U10 revision 21](../../../../../plan/pending/u10-advanced-acoustic-mac.md)

The [showcase](../../../../../showcases/acousticfama/README.md) runs 12 paired workloads in the same three-node topology. Debug runs use OMNeT++ 6.5.0 and the integrated INET debug library containing the FAMA implementation. Each of the 24 runs completed. Configuration logs, scalar and vector results, and the per-run summary are under `/tmp/inet-u10-comparison.QiyFH4`. The 24 release runs used the integrated release library and produced an identical per-run summary CSV. Release artifacts are in `/tmp/inet-fama-release.t6xvnS`.

The analysis requires identical UDP emission times and byte counts in every ALOHA–FAMA pair. Independent sink ports identify the two streams. This showcase records `messageAge(packetReceived)` at the final UDP sink. Packet copies preserve the simulation message's creation time through both MAC paths. After rounding the reconstructed creation times to the simulation tick, the analysis verifies that every received observation maps to exactly one recorded source offering. All source queues end empty. The analysis reconciles FAMA reservation completions and failures plus queue overflow with application offers, and reconciles ALOHA radio transmissions plus queue overflow with its offers.

Radio-state vectors supply the actual transmit intervals. In this fixed framing fixture, 255 B ALOHA data frames take 0.7925 s, 258 B FAMA data frames take 0.8 s, and 38 B FAMA control frames take 0.25 s. The analyzer accepts only these configured durations and sums control and total frame bytes. The [FAMA protocol test](../../../../../tests/protocol/acousticfama/SlottedFama.test) independently observes frame types and on-air times for a reservation exchange. Each node uses the existing electrical state energy consumer. The analyzer integrates its emitted power vector through 240 s and sums the three radios. The synthetic electrical powers are common to both MACs.

At 150 m and 2 s offer spacing, the three ALOHA runs delivered 0, 20 and 2 records. The corresponding FAMA deliveries were 15, 16 and 20. The FAMA mean delay was 72.05 s in that group over its delivered records by run. The two ALOHA runs with deliveries averaged 0.89 s. This fixture includes a positive ALOHA phase control and two overlap conditions, so the data show the effect of traffic phase alongside the difference in access policies.

## Short-range binary tone comparison

The [short-range showcase](../../../../../showcases/acousticfama/README.md#short-range-tone-access)
adds the binary tone MAC at 38 and 75 m while keeping the offered
workload, frame rates and noise settings matched across the three
profiles. There are 12 workload tuples and three profiles. All 36
runs completed in each of debug and release, and the per-run CSVs
matched byte for byte. The original 24 ALOHA and FAMA release runs
also reproduced the previous per-run CSV exactly.

The extended analyzer verifies paired source emissions and matches
each delivery to an offer. It reconciles the final queues and no-ACK
submissions, and adds each 5 ms tone to the medium airtime and
simulated control bytes. Energy includes the tone radios' state
power vectors. The 75 m, 2 s workload averaged a delivery ratio of
0.967 for binary tone access and 0.850 for FAMA. At an 8 s offer
interval both delivered all offers, and binary tone access averaged
91.64 J while FAMA averaged 83.48 J.
