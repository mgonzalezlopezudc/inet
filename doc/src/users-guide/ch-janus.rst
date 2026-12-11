Underwater acoustic communication and JANUS
===========================================

The :ned:`AcousticRadioMedium` provides straight-line propagation at configurable
sound speed, spreading loss, centre-frequency absorption and dimensional noise
and interference. :ned:`JanusNode` adds a traffic application, FIFO queue,
half-duplex radio and replaceable mobility. The :ned:`JanusRadio` defaults to
the original JANUS band.

A baseline message contains 64 logical bits with a CRC. Its abstract transmission
occupies 1.1 seconds, which accounts for the preamble and encoded portion. The
radio models sensitivity, reception arbitration and minimum SNIR. It omits modem
waveforms, frequency hopping, coding, wake-up tones, cargo, multipath and Doppler.
Equivalent powers use the configured path-loss reference distance. Absolute
transducer power, underwater sound pressure and calibrated modem range are
outside the model.

The :ned:`JanusMac` averages received power over 100 ms and compares it with a
fixed background estimate. Set the estimate to match the integrated background
power in the scenario. Ordinary access listens initially for 2.2 seconds and
applies guard time and contention as needed. A valid reservation marks local
occupancy.
The optional ``backgroundEstimationMode = "adaptive"`` computes its first
estimate from 22 consecutive 100 ms observations while access is pending.
Subsequent eligible windows update the estimate more quickly while idle than
while busy. Inspect the ``backgroundEstimate`` vector in the
``AdaptiveBackground`` example. The example uses stable synthetic noise.
A valid repeat announcement marks the predicted occurrence busy at the receiving
node. The optional ``singleRepeatService`` gives an original-band sender with
fixed background sensing one opportunity 10 s after its announcement starts.
It expires if access is busy or the matching follow-up is missing. A FIFO-head
emergency can cancel the repeat and bypass ordinary access while the radio is
free. An emergency behind another packet waits in the FIFO.

The `examples/janus` configurations demonstrate delivery across a 150 m depth
difference, contention between two sensors, and propagation from a mobile node.
In ``SingleRepeat``, ``announceSingleRepeat`` tells the application to queue one
baseline announcement and its follow-up. At seed 0 their departures are 2.2 s and
12.2 s. The timing, queue policy and one-shot lifetime describe the simulator's
service for the Edition A Version 1 baseline. Inspect radio events for
propagation and the MAC's ``channelPower``,
``energyBusy`` and ``accessBusy`` statistics for access decisions.

The JANUS showcases in ``showcases/janus`` walk through these measurements and
compare different sound speeds and sender start times.

The optional ``JanusPer`` feature provides :ned:`JanusPerNode` for synthetic
packet error probability experiments. Pair it with :ned:`AcousticPerMedium`
and configure a phased baseline profile and table. The receiver uses one
whole-frame decision over the modeled 0.2 s preamble and 0.9 s encoded data.
The table supplies packet-level probabilities for the abstract signal model.
