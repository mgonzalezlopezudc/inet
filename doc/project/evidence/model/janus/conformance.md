# JANUS conformance

> **Kind:** decision · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [Verification results](results.md)

Evidence supports the logical baseline format, CRC, both printed interval tables and the abstract timing of the initial band. The verified model includes receive-side occupancy, a fixed-background form of energy detection and a head-of-line emergency bypass.

The fixed background replaces the estimate required by ANEP87-AV1-ESTIMATE. Contention slot alignment and one-repeat prediction are model choices. The threshold radio omits the physical waveform and modem decoding. This is partial model evidence and does not establish device interoperability or complete ANEP-87 conformance.

The [estimator handoff](estimator-design.md) specifies an opt-in calculation. The [cargo investigation](cargo-design.md) identifies missing application-format and receive-boundary evidence. Reservation announcements should use wake-up tones under ANEP-87 Edition A Version 1 §2.1.5. The model covers awake receivers. The [opt-in sender service](scheduling-design.md) uses Annex C repeat index 35 in the initial band. Its single attempt, start-to-start origin, FIFO eligibility and expiration policy are simulation choices. Sender reservations and on-air wake-up signaling are outside its scope. The [edition investigation](edition-comparison.md) does not establish Version 2 behavior.

The [2017 subset closeout](results.md#2017-subset-closeout) covers the original-band baseline and the separate opt-in estimation and scheduled repeat examples. Estimator tracking is verified under synthetic stimuli. Device interoperability and independent field validation remain outside this subset.
