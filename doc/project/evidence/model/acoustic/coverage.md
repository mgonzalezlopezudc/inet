# Analytical acoustic coverage

> **Kind:** evidence · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U2 acoustic PHY plan](../../../../../plan/pending/u2-acoustic-phy.md)

The analytical branch consists of the reference conversion and dimensional
medium with either flat background noise or the optional frequency-dependent
noise spectrum. The [showcase](../../../../../showcases/acoustic/README.md)
compares both noise choices and both existing attenuation modes using generic
radios. [Results](results.md) describe the executed examples and their limits.

| Behavior | Evidence |
| --- | --- |
| Reference conversion and independent noise/loss quadrature | [Link budget](link-budget.md) and its Python checks |
| Background spectrum and band integration | `AcousticBackgroundNoise_1.test` and `AcousticNoiseIntegration_1.test` |
| Link-budget invariance and receiver bandwidth | `AcousticLinkBudget_1.test` |
| Center and resolved loss, narrowband convergence, partial and out-of-band interference | `AcousticFrequencyLoss_1.test` |
| Flat and analytical noise on the JANUS observation path | `JanusAcousticNoiseObservation_1.test`, selected separately with JANUS enabled |
| Analytical comparisons and delivery smoke | Four showcase configurations in [results](results.md) |

The noise model's supported radio band is 1–50 kHz, shipping activity is
0–1, and wind speed is 0–15 m/s. Its analytical spectrum is not a field-noise
dataset. The reference conversion is an equivalent plane-wave power proxy;
hydrophone/electrical conversion requires a transducer transfer function.
Generic threshold decisions do not provide a calibrated modem PER. JANUS
observation interoperability does not establish JANUS waveform, demodulation
or conformance, nor does it validate a modem's packet error performance.

Feature isolation, chart regression and statistical regression are separate
integration checks; this evidence does not claim they have been run. Optional
PER profiles and their plots remain outside this analytical branch.

## Sequential laboratory ranging

The [restart fixture](../../../../../tests/protocol/ranging/synthetic-multi-anchor-exchange.md)
uses private request and reply frames. The requester restarts at the first
anchor with a new sequence number. The
[module fixture](../../../../../tests/module/SyntheticMultiAnchorRanging_1.test)
checks missing responders and a stale reply.

The solver and module fixtures named RuntimeRangePosition_1 check
rank, translation, residuals, replacement and expiration. These static
geometry checks do not establish accuracy on moving platforms.

## Observation gateway service

[Exact record selection](../../../../../tests/protocol/maritime/marine-selected-record.md)
tests the selected bytes, deadline and bearer across two different size
limits. It distinguishes shore receipt from terminal TER acknowledgment.

[Adaptive source controls](../../../../../tests/protocol/maritime/marine-adaptive-optical.md)
check IPv4 egress, batch age and receiver identity. Scores use configured
estimates. No online channel measurement or energy accounting is implied.

[UDP and TER selection](../../../../../tests/protocol/maritime/marine-adaptive-ter.md)
checks utility decisions on an exact record and the DTN guard. The
[SAT controls](../../../../../tests/protocol/maritime/marine-adaptive-backhaul.md)
separate binding, outstanding service, history capacity and delivery. A
local UDP handoff cannot establish downstream delivery.

The [linked fixture](../../../../../tests/module/synthetic-multi-anchor-ranging.md)
drives the estimator from four real simulated radio exchanges. It also
checks producer ownership, stop and crash ordering, and fresh acquisition
after restart. Routing remains independent.

## Reproducible channel generation

The [input generator](../../../../../examples/acousticchannels/scripts/generate-bellhop-inputs.py)
enumerates ordered radio pairs, snapshot times and the 9440, 11520 and
13600 Hz grid. A fixed synthetic local datum and bounded homogeneous
environment restrict the numerical comparison to the qualified geometry.

The fixed fixture uses six BELLHOP jobs. The producer runs a separate
direct-path control and 27 frequency and geometry controls. Raw arrival
checks preserve surface and bottom bounce counts. The importer sees only
the validated playback directory. Solver timings and logs stay outside
the checked numerical fixture.

The moving fixture adds 30 production jobs on two directed links. The
[native replay cases](../../../../../tests/module/ImportedGeneratedAcoustic_1.test)
compare starts one nanosecond before and exactly at the 5 s knot.
A packet already in flight retains its departure row. The
[generation instructions](../../../../../examples/acousticchannels/README.md)
identify the single qualified solver binary and its limitations.

The [matched replays](../../../../../showcases/acousticmobilereplay/README.md)
send three isolated observations each. The comparison derives normalized
power from linear SNIR in known noise and uses receiver application identity
for delivery. RMS spread stays metadata. No waveform or measured-link
performance claim follows from these controls.

The [scripted DBR test](../../../../../tests/protocol/underwaterrouting/live-dbr-depth.md)
uses real UDP ingress, a typed producer and exact deadlines. It separates
a replacement from a withdrawal and checks relay restart. The private
broadcast overlay models depth-based forwarding without a field modem.

The [coupled ranging and DBR test](../../../../../tests/protocol/underwaterrouting/runtime-dbr-estimate.md)
checks real radio exchange, frame matching, a biased survey, loss of a fix
and independent restarts. Ranging and IP traffic use isolated media.

The [runtime comparison](../../../../../showcases/underwaterranging/README.md)
uses four deterministic offers and a 10 s observation interval. A passive
recorder distinguishes packet IDs, position validity and radio airtime.
The survey offset makes the relay appear shallower than the source.
Delivery differences here do not establish an accuracy benefit.

The [adaptive observation showcase](../../../../../showcases/maritimegatewayvde/adaptive/README.md)
uses isolated optical and acoustic links, a single gateway queue and a
common shore sink. The three open-path controls each deliver once.
Closing all service windows expires the queued record without delivery.

The [matched policy comparison](../../../../../showcases/maritimegatewayvde/adaptive/comparison.md)
accounts for all four offers under each policy. All arrived within 50 s.
The energy-weighted policy sent one observation over SAT that arrived
after 30 s. Attempt costs are configured scenario inputs.

The [DBR handoff test](../../../../../tests/protocol/underwaterrouting/marine-dbr-observation-handoff.md)
checks original observation bytes and creation time, duplicate suppression,
expiry, local gateway binding and bundle agent admission.

The [scheduled observation showcase](../../../../../showcases/scheduledobservation/README.md)
uses six directed BELLHOP links, separate ranging radios and two scheduled
UDP bundle contacts. Of four offers, two reach shore before expiry.
Removing the relay or the position fix leaves zero deliveries.
