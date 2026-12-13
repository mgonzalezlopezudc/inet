# Empirical reception profile qualification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [source screening](maritime-external-evidence-screening.md), [receiver model](per-receiver.md), [study design](../../../../../plan/pending/maritime-next-five.md#6-p--empirical-acoustic-reception-profile)

## Decision

The 2026-12-13 inventory does not qualify a measured table. No field
outcomes were inspected, no decoder was selected and no empirical
profile was fitted. The existing synthetic profiles retain their scope.

The first candidate is one 64-bit JANUS baseline frame. The
[recording descriptor, Figure 3 and Table V](https://arl.nus.edu.sg/wp-content/uploads/2025/07/Descriptor_The_SFI_Smart_Ocean_Dataset_for_Acoustic_Communications_SODAC.pdf#page=5)
shows 80 medium-frequency cycles. Even granting independence to every
cycle and treating both receivers within a cycle as one group, the
planned split leaves at most 32 independent holdout groups. For three
bins the smallest simultaneous half-width possible under that bound
is sqrt(ln(120)/64), about 0.274. The allowed error is 0.10. At least
240 equally weighted independent holdout groups per bin would be
needed even for zero residual. Adding frames within cycles cannot
close this gap. These counts are feasibility bounds on the published
schedule, not observed decode counts.

The [local catalog](../../standard/anep87-av1/catalog.md) concerns
Edition A Version 1. Reference 8 in the descriptor cites Version 2.
The inventory yielded no verified transmitted bits, authorized
edition comparison, paired receive statistics or independent holdout
for this binding. No recordings or derived outputs are redistributed.
The [WHOI FSK service description](https://acomms.whoi.edu/wp-content/uploads/sites/20/2021/08/Micromodem2-Users-Guide-v1.7.pdf#page=50)
identifies a 32-byte frame. It supplies no eligible-attempt inventory
for the fallback study.

## What a recording must match

[JanusPerRadio](../../../../../src/inet/physicallayer/wireless/janusper/JanusPerRadio.ned)
binds the phased transmitter and receiver. Check the transmitted
baseline fields, timing and CRC against the recording before assigning
an offer ID. The [receiver](../../../../../src/inet/physicallayer/wireless/acousticper/AcousticPerReceiver.cc#L77)
checks whole-frame eligibility on the authorized medium path before
looking up the linear SNIR statistic. Its default JANUS statistic is
the mean. The outcome denominator includes attempted frames whose
decode failed. For example, 60 decodes among 100 attempts with 80
detections gives 40 failures, including the 20 missed detections.
Counting only detected frames gives 20 failures in 80 and answers a
different question.

Reopen qualification only with a rights-cleared acquisition inventory,
independent group definitions, a validated decoder and reconstructed
eligibility and whole-frame statistic for each attempt. Freeze the
profile, bins and group split before accessing outcomes. A missing
eligible outcome or unresolved attempt classification blocks fitting.
