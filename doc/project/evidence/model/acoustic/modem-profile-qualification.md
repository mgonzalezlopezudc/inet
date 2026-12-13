# Acoustic modem timing reference qualification

> **Kind:** measurement · **Status:** snapshot 2026-12-11 · **Seal:** none · **Owns:** — · **Stands on:** [U7 acoustic modem calibration plan](../../../../../plan/pending/u7-acoustic-modem-calibration.md)

U7-C0 inspected INET at `1c42ceef0f` and qualified the U7-C1 offline timing descriptor. WHOI’s *Packet Burst Rates* table gives the following values for FSK Rate 0. [Installation, Testing, Troubleshooting](https://acomms.whoi.edu/micro-modem/installation-testing-troubleshooting/).

| Descriptor item | Source and interpretation |
|---|---|
| `modeId` | INET identifier for the selected FSK Rate 0 reference |
| `serviceBits` | One frame of 32 bytes, equivalent to 256 service bits |
| `bandwidthHz` | 4 kHz for this mode |
| `packetDurationSeconds` | 3.9 s from the packet duration column |
| `ciIncluded` | False. WHOI records the 5 s signal with CI in a separate column. |

The timing table supplies neither a phase breakdown nor a firmware revision for the timing row. WHOI documents DSP 201005d or newer with firmware 25949 or older, a coprocessor, power amplifier and multi-channel analog board in its separate legacy power configuration. That configuration describes the power measurements. [WHOI Micromodem technical notes](https://acomms.whoi.edu/micro-modem/).

Both publicly readable HTML responses were downloaded on 2026-12-11 UTC and retained locally at `/tmp/inet-u7-c0.g5tBR7/`. WHOI identifies its site as all rights reserved. The repository contains the cited timing facts and the response digests.

| Local response | SHA-256 |
|---|---|
| `whoi-timing.html` | `105efbffdb30774c8d0d8a364abafe56073a9b6ee39224f158cee781d3952a71` |
| `whoi-configuration.html` | `7dae1c8ee2fbcf33884a591840be63519dba1938a37f0fe269d3f77a7945af03` |

## INET integration evidence

- The generic transmitter sums the configured preamble and bitrate-derived header and data durations. C1a uses that path with an exact-length ingress filter. [Generic transmitter duration calculation](../../../../../src/inet/physicallayer/wireless/generic/GenericTransmitter.cc#L40).
- The table-driven receiver loads paired metadata and table files. It checks the immutable transmission profile, band, payload and frame lengths and every phase duration before delegating to generic eligibility. C2 needs qualified whole-frame eligible attempts with both decoded and failed outcomes and a matching statistic and channel domain. WHOI’s published timing table provides no such trials. A success-only capture cannot establish the denominator. [Acoustic PER receiver eligibility](../../../../../src/inet/physicallayer/wireless/acousticper/AcousticPerReceiver.cc#L51).
- The existing state-based energy consumer updates electrical power on radio state and signal-part changes. This is the candidate for the synthetic C1b fixture. C3 still requires sourced switching durations and a runtime probe. [State-based energy consumer](../../../../../src/inet/physicallayer/wireless/common/energyconsumer/StateBasedEpEnergyConsumer.cc#L38).

## Verification

```sh
python3 -B -m unittest discover -s examples/acousticmodems -p 'test_*.py' -v
python3 -B examples/acousticmodems/check_modem_profile.py examples/acousticmodems/whoi-fsk-rate0.json \
    --source /tmp/inet-u7-c0.g5tBR7/whoi-timing.html
```

All six tests passed. The retained manufacturer response matched the descriptor digest and the checker returned 3,900,000,000 ticks at nanosecond resolution.

## Synthetic electrical profile

The debug module test `AcousticModemEnergyProfile_1.test` ran both idle-power configurations with actual acoustic UDP frames and the existing state-based energy consumer. At 1,000 bps with 63 B of carrier headers, the 412 B UDP payload occupies 3.8 s plus a 0.1 s preamble. The peer sends 174 B of payload with a 0.104 s preamble, giving 2 s of airtime. The tested radio transmits from 1 to 4.9 s and receives from 6.1 to 8.1 s. The test samples its 100 J storage at 10 s.

The residual energy is 67.39 J with 0.1 W idle and 67.8 J with zero idle power. These synthetic settings qualify the existing accounting path for C1b. The published device phase timings, switching power and empirical reception measurements remain separate qualifications. Debug artifacts are under `/tmp/inet-modem-energy.DyEyBE/AcousticModemEnergyProfile_1`.

## Fixed service duration in the radio

The opt-in `AcousticModemTiming` feature composes a packet filter and
the existing GenericRadio. Give the medium a maximum transmission
duration of at least 3.9 s. The filter accepts a 256-bit service unit
with the protocol tag expected by GenericRadio. It rejects a
per-packet bitrate request so the configured duration holds for
every admitted packet. The simulated radio allocates 56 generic
header bits and transmits at 80 bit/s with 4 kHz analog bandwidth.
This allocation models the aggregate timing reference. The vendor
phase structure and empirical reception thresholds remain unqualified.
[Composition](../../../../../src/inet/physicallayer/wireless/acousticmodemtiming/FixedModemTimingTx.ned) · [Reviewer test](../../../../../tests/protocol/acoustic/modem-timing.md).

Both fixture configurations passed in debug and release. The fixed
service sent one unit from 7 to 10.9 s. At 300 m, the receiver reported
arrival from 7.2 to 11.1 s and delivered the unit at 11.1 s. The
31-byte, 33-byte, and bitrate-override offers produced three filter
drops and zero additional transmissions. The direct GenericRadio
control sent and received all three lengths without overrides at the
expected variable durations.

## Seeded threshold comparison

The [runtime showcase](../../../../../showcases/acousticmodems/README.md)
checks actual transmission-start events, sink deliveries, and the
recorded noise sample for each trial. At 300 m with 1 µW transmit
power and a 14 dB threshold, all 192 trials per build match the
independent ceiling of 6.896 pW. The quiet, transition and noisy controls
deliver 64, 42 and 0 service units respectively, out of 64 attempts
each. Debug and release reproduce the same Wilson intervals and plot.
An independent release build with `AcousticModemTiming` as its sole
requested feature root reproduced the same 192 outcomes and summary.

The generic radio inserts a typed PHY header before transmission. Its transmitter derives header and data intervals from separate bit counts and the chosen bitrate. Fitting the aggregate 3.9 s by adjusting those quantities would assign phases without evidence. A C1a adapter needs to carry the exact-sized service unit through the radio while representing one abstract duration, and must refuse unsupported lengths before constructing a transmission. [Generic encapsulation](../../../../../src/inet/physicallayer/wireless/generic/GenericRadio.cc#L25) · [Generic timing](../../../../../src/inet/physicallayer/wireless/generic/GenericTransmitter.cc#L40).
