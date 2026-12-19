AIS Reception and Overlapping Bursts
====================================

Two AIS bursts that overlap on the same VHF channel can produce the exact same
minimum signal-to-noise-and-interference ratio (SNIR) yet have opposite
decoding outcomes. These scenarios isolate how received power, interference
timing, and channel separation govern AIS reception by placing a dual-channel
shore monitor opposite one or two stationary base stations. Using identical
traffic and propagation geometry, you compare INET's default power-threshold
receiver against the calibrated packet-level GMSK receiver.

.. graphviz::

   digraph ais_phy {
       rankdir=LR;
       graph [bgcolor="#f5f9fb", pad=0.25];
       node [shape=box, style="rounded,filled", fontname="DejaVu Sans", fontsize=13,
             color="#00756f", fillcolor="#cfede8", fontcolor="#12334c", margin="0.18,0.12"];
       edge [fontname="DejaVu Sans", fontsize=12, color="#2856a1", fontcolor="#12334c",
             penwidth=1.8, arrowsize=0.8];
       source [label="Source\nMMSI 001234500"];
       interferer [label="Interferer\nMMSI 001234501"];
       monitor [label="Shore monitor\nAIS 1 and AIS 2 receivers", fillcolor="#12334c", fontcolor="white", color="#12334c"];
       source -> monitor [label="Wanted report"];
       interferer -> monitor [label="Same or separate channel"];
   }

.. video:: phy-packets.mp4
   :width: 100%
   :align: center

   ``TrainingOverlap``, run 0. The interfering burst follows the source by
   about 417 µs. The recording extends the run from 60 ms to 20.06 s to show
   repeated overlaps.

From a burst to a decoding decision
-----------------------------------

Received radio power in dBm expresses power relative to :math:`1\;\text{mW}`
on a logarithmic scale, :math:`P_{\text{mW}} = 10^{P_{\text{dBm}}/10}`, so a
3 dB difference corresponds to roughly a factor of two in linear power. During
a same-channel overlap, thermal noise :math:`N` and interfering power
:math:`P_i` add in linear units before taking the ratio against the wanted
signal :math:`P_s`:

.. math::

   \text{SNIR} = \frac{P_s}{N + P_i}.

Outside the overlap interval, :math:`P_i = 0` and only background noise
remains.

Recording only the *minimum* SNIR across a burst discards two decisive facts:
how long the interference lasted, and *which symbols* it corrupted. Every AIS
burst opens with an 8-bit power ramp-up followed by a 24-bit alternating
training sequence that the receiver uses for symbol timing and carrier
synchronization. Interference hitting those early acquisition symbols degrades
demodulation far more severely than an equally strong burst arriving near the
end of the payload.

Whereas a hard threshold model applies a deterministic pass/fail cutoff, the
packet-level Gaussian minimum shift keying (GMSK) model evaluates the burst's
time-varying SNIR profile and computes a packet error probability (PER). A PER
of 0.16 means that across many independent trials under identical conditions,
roughly 16 in 100 bursts fail—so in any single trial, both a decoded burst and
a lost burst are physically plausible. Always inspect the computed error
probability first, then examine the realized outcome for a chosen seed.

Controlling what reaches the monitor
------------------------------------

In a full maritime scenario, vessel motion, varying payload lengths, and
dynamic MAC slot selection all shift reception conditions at once. Here, two
fixed base stations generate repeatable bursts with controlled timing offsets
relative to a shore monitor at the origin, with the wanted source positioned
1 km away so received power stays constant throughout every burst.

The suite begins with a weak-link control (``WeakLink``) where the interferer
is absent and added system loss lowers the wanted signal power, testing how
each receiver handles a weak but isolated transmission. The overlap
configurations then restore the stronger link and introduce the second
station so that both power margin and arrival timing enter the decision.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 27-43

Because each base station schedules slots against its own UTC clock, adjusting
``utcEpoch`` shifts the alignment between local slots and simulation time
without moving any station. In the overlap suite, the wanted burst starts at
5 ms of simulation time, whereas the late interferer begins about 20 ms later.
To determine the exact overlap window at the monitor's antenna, add each
station's propagation delay before subtracting their start times; a small
residual offset remains because the two transmitters sit at different ranges.

Read a burst from left to right
-------------------------------

Picture each arriving burst as a time interval from its first arriving energy
to its last:

.. math::

   \Delta t_{\text{overlap}} = \max\bigl(0,\; \min(t_{\text{end},1}, t_{\text{end},2}) - \max(t_{\text{start},1}, t_{\text{start},2})\bigr).

Comparing that overlap span against the ramp-up and training region in the
figure below reveals what a scalar minimum-SNIR metric conceals.

When running comparisons, keep the configuration name fixed while toggling run
0 (threshold receiver) and run 1 (GMSK receiver). To isolate overlap timing,
compare ``TrainingOverlap`` against ``LateOverlap`` at the *same* run number.
Finally, ``SeparateChannels`` serves as a frequency-domain control, confirming
that the dual-channel monitor decodes simultaneous bursts cleanly when they
occupy AIS 1 and AIS 2 independently.

Run the showcase
----------------

Load the INET environment and launch Qtenv from ``showcases/ais/phy``. Run 0
selects the threshold receiver and run 1 selects the calibrated GMSK receiver:

.. code-block:: sh

   inet -u Qtenv -c LateOverlap -r 0
   inet -u Qtenv -c LateOverlap -r 1

Press **Run** (F5) to watch AIS bursts propagate across the canvas; the
monitor's annotation displays the active reception mode and updates its
decoded-report counter as bursts arrive. For headless batch comparisons across
all four configurations and both receiver models, run:

.. code-block:: sh

   for config in WeakLink TrainingOverlap LateOverlap SeparateChannels; do
       inet -u Cmdenv -c "$config" -r 0..1
   done

Generate the summary chart from the transmitted-report scalars at the sending
MACs and the decoded-report count at ``monitor.reporting`` (using the Python
environment with OMNeT++ result analysis and Matplotlib):

.. code-block:: sh

   python plot.py results results/reception.png

Weak link
---------

``WeakLink`` runs a single transmitter whose added free-space system loss
brings received power down to roughly −114 dBm—well below the threshold
receiver's −107 dBm eligibility cutoff. The threshold receiver therefore
discards every burst (0 decoded). By contrast, the GMSK receiver attempts each
burst with a predicted packet error probability of about 16% for the first
base-station report, decoding 41 of 48 reports over the 300-second run.

Same-channel overlap
--------------------

``TrainingOverlap`` and ``LateOverlap`` use the exact same pair of stations on
AIS 1 (161.975 MHz), arriving at the monitor at about −101 dBm (wanted) and
−103 dBm (interferer). Only the interferer's shore clock shifts between the
two configurations. For the wanted burst at 9,600 bit/s, the 8-bit ramp-up
lasts about 0.83 ms and the 24-bit training sequence occupies the next 2.50 ms.

.. figure:: figures/overlap.svg
   :width: 100%
   :alt: Early interference covers training and overlaps 23.85 ms of the burst. Late interference covers just the last 4.27 ms.

   Time is measured from the wanted burst's arrival at the monitor. Blue marks
   the training sequence and orange marks the interfering overlap; the PER
   column gives the GMSK model's error probability for the wanted report. Both
   runs share the same minimum SNIR—only the top run exposes the training
   sequence to interference.

.. list-table::
   :header-rows: 1

   * - Configuration
     - Interferer starts after wanted RF arrival
     - RF overlap
     - Wanted GMSK packet-error probability
     - Wanted report in GMSK
   * - ``TrainingOverlap``
     - 0.418 ms, during ramp-up
     - 23.85 ms
     - 45.6%
     - Lost
   * - ``LateOverlap``
     - 20.001 ms, after training
     - 4.27 ms
     - 11.7%
     - Decoded

Both runs experience the same minimum SNIR during overlap—about 1.83 dB—and
the threshold receiver rejects the wanted burst in both cases. In GMSK mode,
however, the early interferer blanks the entire training sequence plus most of
the payload (45.6% PER, lost), whereas the late interferer touches only the
tail of the payload (11.7% PER, decoded). Both outcomes use the same seed set
and receiver random-stream position.

Separate channels
-----------------

In ``SeparateChannels``, the wanted source transmits on AIS 2 (162.025 MHz)
while the second station transmits on AIS 1. Although the two bursts overlap
in time for about 19.28 ms near 10 s, each monitor receiver is tuned to its
own frequency, so both threshold and GMSK modes decode both reports within the
9.99–10.06 s observation window (with the warm-up period excluding earlier
transmissions from the counts).

Inspecting AIS VHF Bursts in Qtenv
----------------------------------

Run ``WeakLink`` in Qtenv past ``30 s`` to watch the repeated 26.67 ms AIS
bursts arriving at ``monitor`` in Qtenv's bottom packet log:

.. figure:: figures/qtenv-aisphy-packets.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of WeakLink showing repeated AIS VHF burst frames from source to monitor at 10.005, 16.832, 20.005, and 30.005 s.

   Live Qtenv view of ``WeakLink``. Events ``#28`` through ``#65`` log
   repeated ``AIS VHF burst`` transmissions (protocol ``AIS VHF frame Message``)
   from ``source`` to ``monitor``; opening any row in the packet inspector
   shows the 256-bit slot framing, training sequence timing, and GMSK/threshold
   reception decision.

Results for seed set 1
----------------------

.. list-table::
   :header-rows: 1

   * - Configuration
     - Reports sent
     - Decoded with threshold
     - Decoded with GMSK
   * - ``WeakLink``
     - 48
     - 0
     - 41
   * - ``TrainingOverlap``
     - 2
     - 0
     - 0
   * - ``LateOverlap``
     - 2
     - 0
     - 1
   * - ``SeparateChannels``
     - 2
     - 2
     - 2

Because those counts reflect a single seed set, you can inspect the exact
underlying PER calculation for every attempted GMSK burst by enabling debug
logging on the monitor's receivers. Each decision line prints the transmission
ID, carrier frequency, wanted power, training start time, packet-error
probability, and final outcome:

.. code-block:: sh

   inet --debug -u Cmdenv -c LateOverlap -r 1 \
       --cmdenv-express-mode=false --cmdenv-log-level=warn \
       '--*.monitor.radio.receiver[*].receiver.cmdenv-log-level=debug'

In these scenarios, the scalar radio medium models AIS 1 and AIS 2 as
independent channels, while the GMSK receiver evaluates packet-level decoding
from the exact power and time-overlap geometry of each burst and its
interferers.
