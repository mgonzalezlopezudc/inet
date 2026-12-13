Mobile Acoustic Channel Replay
==============================

Two survey nodes travel along parallel tracks with 150 m separation.
Both configurations send three identical UDP observations. The imported
medium selects delay and gain using the declared tracks and departure
time. The analytical medium computes those values from the same
trajectory and direct-path model.

.. figure:: media/mobile-departures.svg
   :align: center
   :width: 100%
   :alt: Both endpoints move east at 1 m/s and remain 150 m apart.

   Each row shows both positions at departure. The dotted lines follow
   the moving endpoints. The arrows give the propagation delay in both runs.

Does motion imply a changing delay?
-----------------------------------

Stand on one of the moving platforms. If the other keeps the same
course and speed, its bearing and range stay fixed. In coordinates,
subtract the two positions at the same instant. Any translation common
to both cancels. Dividing the length of that difference by the sound
speed gives a useful direct-path prediction.

At 150 m separation the prediction is 100 ms. Now let the receiver
open the range by 1 m every second. Each additional meter costs about
0.667 ms at 1,500 m/s. Over eight seconds the change is only about
5.3 ms. Plotting absolute arrival times would largely hide it behind
the spacing between sends. Plot **arrival time minus departure time**
for corresponding signal edges instead.

The replay samples the channel at discrete times. Between updates the
previous sample remains in force, a technique called a zero-order
hold. A smooth track can therefore produce steps in delay. To identify
the cause, mark the snapshot times on the plot and compare the steps
with the distance at those instants. Finer sampling can reduce the
steps even when the underlying motion is unchanged.

Keeping motion and channel data consistent
------------------------------------------

A replay has two inputs that must describe the same experiment. The
first says where each endpoint is at time t. The second says what
happens to a signal that leaves one endpoint for the other at t.
An apparently successful run can still be misleading if the animation
follows one track while the channel was prepared for another.

The ``MobileChannelReplay`` network contains a surveyor and a logger.
Each has one acoustic interface. A UDP application sends a 16-byte
observation at 1, 6 and 11 s. Both nodes are 10 m below the surface.
In the local coordinate system east and south are positive in the
horizontal plane and height increases upward. Both nodes move east
at 1 m/s. A change in the absolute x coordinate is therefore a poor
test of whether the link itself has changed.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 38-49

In this configuration the medium owns the channel data. The binding
maps endpoint ``a`` to the surveyor radio and ``b`` to the logger radio.
Each ``MobileAcousticMobility`` instance reads the corresponding track
from that same data source. The control uses ``BonnMotionMobility`` to
replay those positions while the analytical medium computes the link.
Check the two endpoint identifiers before inspecting any power values.

Read one observation end to end
--------------------------------

For the first packet, mark 1.000 s on the transmit trace. The leading
edge should arrive at 1.100 s. A 10 ms frame finishes arriving at
1.110 s. The last of those times is the earliest instant at which the
logger has the whole frame. The distinction matters when comparing
a propagation plot with an application's delivery log.

The replay gain is 0.000040. Multiplying by the 1 µW transmit power
gives 40 pW at the receiver. Dividing by 1 pW of background gives
a linear SNIR of 40. This is roughly 16 dB. The analytical gain is
larger, yet the delay is the same. A comparison based solely on UDP
counts would miss almost a factor of thirteen in received power.

The second study below uses a different dataset. Its two rays can
arrive at different times. The first arrival provides a timing
reference while the sum of the ray powers describes received energy
per unit time. This reduction discards relative phase. Compare it
with :doc:`coherent reflection over the sea <../../wireless/maritimepropagation/doc/index>`
where a second path can actually reduce received power.

Running the Showcase
--------------------

Enable ``MobileAcousticReplayShowcase`` and run from
``showcases/acousticmobilereplay``.

.. code-block:: sh

   inet -u Cmdenv -c Imported -r 0
   inet -u Cmdenv -c Analytical -r 0
   python3 check_replay.py results

Results
-------

Each configuration delivered three observations with 100 ms propagation
delay. The imported gain of 0.00004 produced a linear SNIR of 40. The
analytical gain was approximately 0.000517 and yielded a linear SNIR of
517. The imported gain is a synthetic input.

What changes when the receiver moves away?
------------------------------------------

In the separate ``generated.ini`` experiment, the receiver moves from
150 to 160 m away. At each departure the two models use the same
distance. The analytical model evaluates a direct path. The generated
channel uses the first BELLHOP arrival for delay and adds the powers
of two rays. Each offer falls exactly on a snapshot tick.

.. figure:: figures/gain.svg
   :width: 100%
   :alt: Delay increases from 100.667 to 106.190 ms. Analytical power gain falls from 5.11 to 4.70 and generated gain from 0.87 to 0.78, in units of ten to the minus four.

   Each pair represents one departure. Delay agrees to the nearest
   microsecond. The bars share a zero origin. At 1 s the analytical
   gain is about 5.9 times the generated gain.

Both moving runs delivered all three observations. Delivery counts
alone would hide the difference in received power. Compare the two
fixed runs to remove motion from the experiment.

.. code-block:: sh

   runs=$(mktemp -d)
   for c in AnalyticFixedReplay GeneratedFixedReplay AnalyticMovingReplay GeneratedMovingReplay; do
       mkdir "$runs/$c"
       inet --release -u Cmdenv -f generated.ini -c "$c" -r 0 --result-dir="$runs/$c" || exit 1
   done
   python3 ../acousticchannels/plot_comparison.py --generated "$runs" --output "$runs/plots"

The README explains how to regenerate and check the dataset.
:download:`README <../README.md>`
