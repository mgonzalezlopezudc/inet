# Slotted FAMA framing and radio timing qualification

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U10 plan](../../../../../plan/pending/u10-advanced-acoustic-mac.md)

The private profile uses a fixed 22-byte MAC header and a four-byte FCS.
Only DATA has an optional service payload. The FCS uses CRC-32/ISO-HDLC over
the serialized MAC header and DATA payload. The checksum is written in
network byte order. The GenericRadio header lies outside the checksum.
The [reviewer frame reference](../../../../../tests/protocol/acousticfama/slotted-fama-frame.md)
gives the byte layout and expected vectors.

The `AcousticReservationMac` feature registers a local INET protocol and
the corresponding GenericRadio discriminator 1016 with the simulation's
INET PHY protocol group. That group assigns 1012 to AckingMac and 1013 to
CSMA/CA. The regression checks both existing representations. The
discriminator is local to INET. The DATA service selector uses the
registered EtherType of the encapsulated service.

The existing [MacProtocolBase](../../../../../src/inet/linklayer/base/MacProtocolBase.cc)
registers the network interface. [AcousticTdmaMac](../../../../../src/inet/linklayer/acoustic/AcousticTdmaMac.cc)
shows one queue-owned frame handed to the radio when the access timer is
due. The transmission state change callback releases the MAC's occupancy,
switches back to receive mode and resumes queue acquisition. FAMA will need
its own pending-packet owner because a DATA transmission alone leaves the
exchange awaiting a valid ACK. The existing `AckingMac` uses its own
framing and acknowledgement mechanism.

The [radio framing fixture](../../../../../tests/module/AcousticFamaPhyFraming_1.test)
uses a dimensional GenericRadio pair with the acoustic threshold receiver.
It sends isolated 26-byte control and 246-byte DATA MAC frames at 1 and
3 seconds. A 12-byte PHY header, 0.155 s preamble and 3200 bit/s yield
durations of 0.25 and 0.8 s. The expected receive intervals at 300 m with
1500 m/s propagation are [1.2, 1.45] and [3.2, 4.0] seconds. Seed 0 is
fixed for both runs. The overlap run adds a simultaneous equal-power
control, observes its corrupted reception, and checks delivery of the
later isolated DATA.

On 2026-12-11, OMNeT++ 6.5.0 native `opp_test` in debug mode passed
`AcousticFamaFrame_1.test`, `AcousticFamaPhyFraming_1.test` (two runs),
and `AcousticInterfaceSerialization_1.test`. The harness compiled the new
message and codec into its executable and linked the current INET debug
library. Logs and generated sources are under `/tmp/inet-u10-frame.94dxuK`.

The receiver copies arrival start and end into `SignalTimeInd` before
GenericRadio removes the PHY header. The MAC checks the tag against the
current phase and arrival slot. The [single-attempt exchange test](../../../../../tests/protocol/acousticfama/SlottedFama.test)
verified fourteen runs using production UDP and acoustic radios, including an
ACK departure at the exact DATA completion tick, the two neighboring
propagation delays, CTS and ACK collisions, foreign carrier deferral, and
missed-departure and DATA admission controls.
Its reviewer document describes the cases and includes the frame overhead.

The [retry test](../../../../../tests/protocol/acousticfama/SlottedFamaRetry.test)
verified ten additional runs. It checks four total attempts when
`maxRetries=3`, three draws at window four, zero draws at window one, and
one UDP delivery when ACK loss forces a second exchange for the same DATA.
The peer chooses the next slot locally, including foreign deferral during
backoff. It also checks the latest feasible attempt, the first infeasible
attempt, conflict and capacity refusal in the history, and identity
allocation after stop or crash. All five FAMA framing, radio, protocol and
legacy framing test files passed against the integrated debug library in
`/tmp/inet-u10-integrated.UiaLJA`.

The regular build enables the feature for test discovery. A scenario
selects the interface explicitly. In the scratch feature configuration
`/tmp/inet-u10-feature.gftJc1`, disabling `AcousticReservationMac` excluded
its source directory and NED package while `AcousticNetworking` remained
enabled. This verifies the feature configuration and generated exclusion
options.

The [Slotted FAMA paper](https://web.mit.edu/millitsa/www/resources/pdfs/marcal.pdf)
motivates slotted RTS/CTS reservations and the backoff behavior. The proposed
format, sequence identifier and checksum are private fixture decisions.
