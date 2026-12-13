AIS Reception and Overlapping Bursts
====================================

These scenarios show how signal power, the timing of an overlapping burst, and
channel selection affect AIS reception. A shore monitor listens on both AIS
channels while up to two base stations transmit ordinary AIS reports. Compare
the default threshold receiver with the calibrated packet-level GMSK receiver
using the same traffic and propagation settings.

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

From a burst to a decoding decision
-----------------------------------

Power in dBm describes a level relative to 1 mW. A difference of
3 dB between two bursts means that one carries about twice the
received power of the other. To find the wanted signal's margin
during overlap, add noise and competing power in linear units before
taking the ratio. Outside the overlap the competing term disappears.

A minimum ratio records the worst instant. It loses two pieces of
information. How long did that condition persist, and which part of
the burst did it cover? Early symbols help the receiver acquire the
burst. A disturbance over those symbols can have a different effect
from an equally strong disturbance near the end. Use the shaded
training interval below to distinguish those cases.

The Gaussian minimum shift keying (GMSK) model assigns a packet error
probability. A probability of 0.16 means that many independent trials
under identical conditions would lose about 16 in 100 on average.
One decoded burst and one lost burst are both plausible. Compare the
probabilities first, then inspect the outcomes for the selected seed.

Controlling what reaches the monitor
------------------------------------

A normal vessel simulation has many reasons for a change in
reception. Ships move, reports vary in length and the MAC can
choose a new opportunity. Here two base stations let us create
repeatable bursts with a controlled start offset. The monitor is
at the origin and the wanted source is 1 km away. There is no
navigation maneuver to change the received level during a burst.

Begin with the weak-link control. The interfering station is absent.
A fixed system loss lowers the received power. This case asks how
the two reception models treat a weak but isolated report. The
overlap cases restore the stronger source and introduce another
station. Now both the received levels and the timing of the
interference matter.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 27-43

The stations schedule reports against their own UTC clocks.
Changing ``utcEpoch`` changes the relation between the local slot
and simulation time. It does not move a station. For example, the
wanted report starts at 5 ms of simulation time. In the late case
the second burst starts about 20 ms later. To measure overlap at
the monitor, add each propagation delay before subtracting those
start times. A small difference remains because the transmitters
are at different ranges.

Read a burst from left to right
--------------------------------

For each received burst draw an interval beginning with the
first arriving energy and ending with the last. The overlap starts
at the later of the two beginnings and ends at the earlier of the
two endings. Negative lengths mean there is no overlap. Then
compare that interval with the ramp and training region marked
in the figure below. A minimum signal-to-noise-and-interference
ratio (SNIR) contains no indication of where the minimum occurred.

The two run numbers switch the reception calculation. Keep the
configuration name fixed when comparing them. To isolate time
overlap, compare training and late interference at the *same*
run number. Finally use separate channels as a control for the
frequency dimension. Agreement there helps distinguish a receiver
that can process two independent channels from a receiver that
must separate signals in the same band.

Run the showcase
----------------

Load the INET environment and open Qtenv from ``showcases/ais/phy``.
Run 0 selects threshold reception and run 1 selects GMSK.

.. code-block:: sh

   inet -u Qtenv -c LateOverlap -r 0
   inet -u Qtenv -c LateOverlap -r 1

Use **Run** (F5) to watch AIS bursts propagate. The monitor's canvas annotation
shows its reception mode and displays the decoded-report count after a report
arrives. For fast headless comparisons, run both modes of each configuration.

.. code-block:: sh

   for config in WeakLink TrainingOverlap LateOverlap SeparateChannels; do
       inet -u Cmdenv -c "$config" -r 0..1
   done

The plot script reads the transmitted-report counts from the sending MACs and
the decoded-report count from ``monitor.reporting``. Run it in the Python
environment that provides OMNeT++ result analysis and Matplotlib.

.. code-block:: sh

   python plot.py results results/reception.png

Weak link
---------

``WeakLink`` has one transmitter. Added free-space system loss places its
received power near −114 dBm. This is below the threshold receiver's −107 dBm
eligibility setting. The GMSK receiver attempts the same bursts and predicts
about 16% packet error for the first base-station report. In the 300-second
run, the monitor decodes 41 of 48 reports in GMSK mode. The threshold
receiver's decoded count is zero.

Same-channel overlap
--------------------

``TrainingOverlap`` and ``LateOverlap`` contain the same pair of transmitters.
The wanted burst and the interferer reach the monitor at about −101 dBm
and −103 dBm respectively, both on AIS 1 at 161.975 MHz. The interferer's shore
clock shifts its transmission between the two runs. For the wanted burst,
the eight-bit ramp lasts about 0.83 ms. The 24 training bits take a further
2.50 ms.

.. figure:: figures/overlap.svg
   :width: 100%
   :alt: Early interference covers training and overlaps 23.85 ms of the burst. Late interference covers just the last 4.27 ms.

   The clock starts when the wanted burst arrives. Blue marks training
   and orange marks overlap. The packet error rate (PER) column gives
   the GMSK model's probability for the wanted report. Both runs reach
   the same minimum signal-to-noise-and-interference ratio. Which one
   exposes the training sequence to interference?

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

The minimum SNIR during overlap is about 1.83 dB in both runs. The threshold
receiver rejects both wanted bursts. In GMSK mode the earlier interferer
affects all training bits and most of the data. The later one affects only
the last part of the data. The two selected outcomes use the same seed set
and the same receiver random stream position.

Separate channels
-----------------

In ``SeparateChannels``, the wanted source sends on AIS 2 at 162.025 MHz
while the second station sends on AIS 1. The bursts overlap for about
19.28 ms near 10 seconds. Each receiver is tuned to one band, so both modes
decode both reports in the observation window from 9.99 to 10.06 seconds.
The warm-up period excludes the source's earlier transmissions from the
reported counts.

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

The counts are outcomes from one seed set. To see the calculated probability
for each attempted GMSK reception, enable debug logging for the monitor's
receivers. A decision line lists the transmission ID, frequency, wanted power,
training start, packet-error probability, and outcome.

.. code-block:: sh

   inet --debug -u Cmdenv -c LateOverlap -r 1 \
       --cmdenv-express-mode=false --cmdenv-log-level=warn \
       '--*.monitor.radio.receiver[*].receiver.cmdenv-log-level=debug'

The scalar medium in these scenarios models the two nominal AIS channels as
independent. The GMSK mode models reception at packet level using the power
and timing of the burst and interference.
