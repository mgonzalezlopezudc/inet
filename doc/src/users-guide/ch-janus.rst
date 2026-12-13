Underwater acoustic communication and JANUS
===========================================

Start with one reception
------------------------

Enable ``Janus`` and ``JanusExamples``. From ``examples/janus`` run ``inet
--release -u Qtenv -c PointToPoint -r 0``. The initial listen, the
transmission and the transit through water are three different intervals. For
a first departure at 2.2 s, a 1.1 s frame and a 150 m path at 1,500 m/s,
expect the last bit at 3.4 s.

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

.. figure:: maritime/janus.webp
   :width: 90%
   :alt: Two outer transmitters send to a listener in the middle.

   ``SimultaneousStart`` in ``showcases/janus`` at 2.3 s. Both
   transmissions started at 2.2 s. The central listener sees the first
   arrivals now, a full frame duration before it can check the CRC.

Distinguish energy from reservations
------------------------------------

A receiver can measure energy without decoding a packet. It can also know
that a future interval is reserved while the water is quiet. Compare
``energyBusy`` and ``accessBusy`` at the same node before looking at the
transmit queue.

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

The ``examples/janus`` configurations demonstrate delivery across a 150 m depth
difference, contention between two sensors, and propagation from a mobile node.
In ``SingleRepeat``, ``announceSingleRepeat`` tells the application to queue one
baseline announcement and its follow-up. At seed 0 their departures are 2.2 s and
12.2 s. The timing, queue policy and one-shot lifetime describe the simulator's
service for the Edition A Version 1 baseline. Inspect radio events for
propagation and the MAC's ``channelPower``,
``energyBusy`` and ``accessBusy`` statistics for access decisions.

The JANUS showcases in ``showcases/janus`` walk through these measurements and
compare different sound speeds and sender start times.

Choose a reception model
------------------------

The optional ``JanusPer`` feature provides :ned:`JanusPerNode` for synthetic
packet error probability experiments. Pair it with :ned:`AcousticPerMedium`
and configure a phased baseline profile and table. The receiver uses one
whole-frame decision over the modeled 0.2 s preamble and 0.9 s encoded data.
The table supplies packet-level probabilities for the abstract signal model.

To choose between a threshold and a packet error table, see
:doc:`ch-acoustic`. For experiments with reservations and motion, see the
:docs:`JANUS studies <showcases/janus/index.html>`. To export validated
receptions as observations over UDP, continue with :doc:`ch-observations`.
