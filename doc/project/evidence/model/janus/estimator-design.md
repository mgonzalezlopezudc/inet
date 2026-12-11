# JANUS initial-band background estimator handoff

> **Kind:** decision · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [JANUS 2017 source](../../protocol/janus/standards.md), [U1 plan](../../../../../plan/pending/u1-janus.md)

The source is ANEP-87 Edition A Version 1, SHA-256 `df846a438cb21211ca2fa5beb63cf67ebf38c45920477a46cff9f9d05cd536fb`. Section 2.2.1 requires full-band observation immediately before a planned ordinary transmission for at least 352 chips, followed by a busy decision on a 16-chip observation exceeding the estimated background by more than 3 dB. The estimation method is open. The source recommends faster tracking during silence than during busy periods and states that very different false-alarm or missed-detection rates can affect compliance. The initial band uses a 6.25 ms chip, a 100 ms observation and a 2.2 s minimum acquisition. [ANEP-87 §2.2.1, PDF pp. 24–25](https://jedi-sec.us/downloads/MISC_PDF/ANEP-87%20EDA%20V1%20E.pdf#page=24)

## Proposed calculation

The following is a model choice for a new `adaptive` setting. The existing `fixed` mode retains its current threshold, signals and event sequence. Values below are in linear in-band watts.

1. On acquiring an ordinary packet, reset the adaptive estimator and collect 22 consecutive 16-chip window means while the radio is in receive mode. Each window contributes equally. Use an incremental arithmetic mean to avoid summing large finite measurements. Do not emit a busy decision from the first 21 windows.
2. At the end of window 22, complete the arithmetic mean and publish it. Evaluate that window with the newly available estimate and a strict comparison `power > estimate * 10^0.3`. Preserve the existing priority 1 observation timer so same-time receive completion and packet delivery are processed first.
3. In subsequent windows, compare against the pre-update estimate. If the energy comparison is busy, update `estimate += (power - estimate) / 32`. If it is idle, update `estimate += (power - estimate) / 4`. Recorded occupancy independently contributes to the access-busy decision and guard.
4. On transmission, the observation timer is inactive. After TX completion the radio returns to receive mode. The next ordinary packet starts a new 22-window acquisition, including when a second packet is already queued. Emergency traffic follows the existing direct path. When idle without pending work, schedule no observations.

An externally interrupted listening interval cannot count toward the 352-chip acquisition. The implementation must detect a non-receive radio mode and restart acquisition after receive mode resumes. A reception occurring while the radio remains in receive mode is an eligible power sample. No samples span the transmitting interval. No long-term history is retained between packets in this initial model.

The first 22 windows cannot be classified against an estimate that has not yet been constructed. The 22nd observation is a busy decision after constructing the mean. Recorded reservation announcements can update occupancy before that decision. The minimum sensing interval must still precede a later departure if a receiver-mode interruption occurs during backoff.

## Independent numerical examples

After 22 equal samples of 1 pW, the initial estimate is 1 pW. The busy boundary is approximately 1.995262315 pW. A subsequent 1.5 pW window is idle and updates the estimate to 1.125 pW. A second 1.5 pW idle window updates it to 1.21875 pW.

Starting from the same initial estimate, a 3 pW window is busy and updates it to 1.0625 pW. A second 3 pW busy window updates it to 1.123046875 pW. These paired steps check that the busy update reacts more slowly. Equality at the computed threshold is idle. Measurements must be finite and nonnegative. With a zero initial mean, zero power is idle and positive power is busy.

An initial transient is part of the mean. Twenty-one 1 pW windows followed by one 2 pW window yield a 23/22 pW estimate and an approximately 2.086 pW busy threshold. The 2 pW window is therefore idle. This illustrates the model's sensitivity to initial-window contamination and is not an external false-alarm or missed-detection validation.

The initial acquisition does not classify earlier windows retrospectively. For 20 windows at 1 pW, a 21st at 3 pW and a 22nd at 1 pW, the mean is 24/22 pW. The 21st exceeds the resulting threshold, but no busy decision or guard is recorded for it. If the final window is idle and there is no received occupancy or other guard, the model may transmit at the end of window 22. This behavior limits shared-band guard claims for activity during acquisition.

For a packet acquired at 1 s with uninterrupted reception, the windows end at 1.1, 1.2, …, 3.2 s. The first 21 power measurements do not emit a busy decision. At 3.2 s the 22nd completes the estimate, is compared, and may permit immediate transmission if occupancy and guard allow. An interruption at 2 s invalidates the partial acquisition. If reception resumes at 2.5 s, the first eligible complete 100 ms sample ends at 2.6 s and the new 22nd ends at 4.7 s. For backoff comparisons after that acquisition, the expected update order in each of the paired examples is compare, emit busy state, then update the estimate. A second queued packet after a 1.1 s baseline departure at 4.7 s starts a new acquisition on RX restoration at 5.8 s, with its earliest initial decision at 8 s.

The deterministic oracle establishes these sample and timing mechanics. The public JANUS reference toolkit has a recorded-waveform MATLAB `mac.m` path that uses moving 352- and 16-chip averages and a factor-two threshold. Its input filtering and averaging differ from this proposal. No matched false-alarm or missed-detection comparison has been executed, so estimator compliance is limited to the tested sensing mechanics. The toolkit revision used for investigation is `f9f63a3831fe4feb5ac28fbbb2d2ff127f2b5415`. [Reference implementation](https://github.com/janus-uw/reference/tree/f9f63a3831fe4feb5ac28fbbb2d2ff127f2b5415)

## Implementation boundary

`JanusMac::acquirePacket` owns the pending packet and begins observation. Fixed mode computes the fixed-threshold decision on every window, including the initial 22 windows. Adaptive mode splits raw measurement from its first busy decision. A radio mode interruption restarts the acquisition and contention count while retaining previously observed guard time and received occupancy. Radio mode changes and timer cancellation must be verified before an implementation claims interrupted-window recovery. The independent timeline must cover an interrupted acquisition, a two-packet TX/RX transition, strict threshold equality and the pre-update threshold in contention.

The maintainer approved the opt-in estimator, its 22 eligible 100 ms observations, and the 1/4 and 1/32 update coefficients for implementation in this session. Fixed mode remains the default.
