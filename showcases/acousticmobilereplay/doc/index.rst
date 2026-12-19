Mobile Acoustic Channel Replay
==============================

Two underwater survey nodes cruise along parallel tracks separated by 150 m,
exchanging three identical UDP observations along the way. This showcase
compares an imported channel medium—which looks up precomputed delay and power
gain from the declared trajectories and packet departure time—against an
analytical medium that evaluates direct-path propagation from the same motion.

.. figure:: media/mobile-departures.svg
   :align: center
   :width: 100%
   :alt: Both endpoints move east at 1 m/s and remain 150 m apart.

   Each row shows both positions at departure. The dotted lines follow
   the moving endpoints. The arrows give the propagation delay in both runs.

.. video:: acousticmobilereplay-packets.mp4
   :width: 100%
   :align: center

   ``Imported``, run 0. Each of the three acoustic reports takes 100 ms to
   reach the logger even as the surveyor moves.

Does Motion Always Imply a Changing Delay?
------------------------------------------

Imagine riding aboard one of the moving platforms. If the partner vehicle holds
the exact same course and speed, its bearing and range never change. Expressed
in coordinates, the direct-path propagation delay depends only on the relative
position vector between the two nodes at departure time :math:`t`:

.. math::

   \mathbf{r}(t) = \mathbf{p}_b(t) - \mathbf{p}_a(t), \qquad
   \tau(t) = \frac{\|\mathbf{r}(t)\|}{c}.

Any translation shared by both platforms cancels out identically. At a constant
150 m separation and sound speed :math:`c = 1{,}500\text{ m/s}`, the direct-path
delay stays fixed at 100 ms.

Now suppose the receiver instead opens the range by 1 m every second. At
1,500 m/s, each extra meter adds roughly 0.667 ms of travel time, so over eight
seconds the delay grows by only about 5.3 ms. On a plot of absolute arrival
times, a 5.3 ms drift would be dwarfed by the multi-second gaps between packets.
Plotting **arrival time minus departure time** for corresponding signal edges
brings that subtle drift cleanly into focus.

Because a time-indexed channel replay samples the acoustic environment at
discrete timestamps, it holds the most recent snapshot constant between updates
(a *zero-order hold*). As a result, even a perfectly smooth trajectory can
produce staircase steps in replayed delay or gain. Marking the snapshot instants
on your plot immediately distinguishes sampling discretization from physical
motion; finer snapshot spacing shrinks those steps without changing the
underlying tracks.

Keeping Motion and Channel Data Consistent
------------------------------------------

Every mobile channel replay relies on two coupled inputs that must describe the
same physical experiment: the node trajectories :math:`\mathbf{p}(t)` and the
channel state experienced by a signal departing at time :math:`t`. A simulation
can appear to succeed while producing misleading results if the mobility module
follows one track while the channel table was generated for another.

The ``MobileChannelReplay`` network pairs a surveyor and a logger, each equipped
with an acoustic interface. A UDP application sends a 16-byte observation at 1,
6, and 11 s. Both nodes operate 10 m below the water surface in a local frame
where east and south are positive horizontally and height increases upward.
Because both platforms translate east at 1 m/s, a changing absolute :math:`x`
coordinate alone never proves that the acoustic link geometry has changed.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 38-49

In ``Imported``, the radio medium owns the channel dataset and maps endpoint
``a`` to the surveyor radio and endpoint ``b`` to the logger radio. Each
``MobileAcousticMobility`` instance reads its own trajectory directly from that
same dataset, guaranteeing lockstep alignment. The ``Analytical`` control uses
``BonnMotionMobility`` to replay the identical positions while computing
direct-path propagation analytically. Always verify the endpoint identifier
mapping before interpreting power measurements.

Reading One Observation End to End
----------------------------------

Trace the first packet across the link: its leading edge leaves the surveyor at
1.000 s and reaches the logger at 1.100 s. For a 10 ms frame, the trailing edge
arrives at 1.110 s—the earliest instant at which the logger holds the complete
packet. Keeping this distinction in mind prevents off-by-frame-duration
discrepancies when comparing physical-layer propagation traces against
application-layer delivery logs.

With a transmitted power of :math:`P_{\mathrm{tx}} = 1\,\mu\text{W}`, a
background noise floor of :math:`N = 1\text{ pW}`, and an imported power gain of
:math:`G = 0.000040`, the received signal power is 40 pW and the linear SNIR is

.. math::

   \mathrm{SNIR} = \frac{G\,P_{\mathrm{tx}}}{N}
   = \frac{0.000040 \times 1\,\mu\text{W}}{1\text{ pW}} = 40 \approx 16\text{ dB}.

Although the analytical medium yields the exact same 100 ms delay, its power
gain is nearly thirteen times larger—a dramatic difference that a comparison
based solely on UDP packet delivery counts would miss completely.

The second experiment below switches to a BELLHOP-generated dataset with two
multipath rays. Its effective channel uses the first arrival as the propagation
delay and sums the ray powers incoherently,
:math:`G_{\mathrm{eff}} = \sum_i |a_i|^2`, discarding relative carrier phase.
Contrast this with
:doc:`coherent reflection over the sea <../../wireless/maritimepropagation/doc/index>`,
where destructive phase interference from a second ray can actually reduce
received power.

Running the Showcase
--------------------

Enable ``MobileAcousticReplayShowcase`` and run from
``showcases/acousticmobilereplay``:

.. code-block:: sh

   inet -u Cmdenv -c Imported -r 0
   inet -u Cmdenv -c Analytical -r 0
   python3 check_replay.py results

Results
-------

Both configurations deliver all three observations with a constant 100 ms
propagation delay. The imported gain of 0.00004 produces a linear SNIR of 40,
whereas the analytical gain of approximately 0.000517 yields a linear SNIR of
517, confirming that the synthetic imported gain governs the replayed link
budget.

Inspecting Replayed Acoustic Packets in Qtenv
---------------------------------------------

Run ``Analytical`` in Qtenv to ``25 s`` to follow the series of mobile survey
packets in Qtenv's bottom packet log:

.. figure:: media/qtenv-mobilereplay-packets.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of Analytical at 25 s showing survey-observation-0 through survey-observation-4 sent from surveyor (10.0.0.1:1025) to logger (10.0.0.2:5000) over UDP.

   Live Qtenv view of ``Analytical`` at ``25 s``. Events ``#29`` through
   ``#301`` log ``survey-observation-0`` through ``survey-observation-4``
   every 5 s from ``surveyor`` (``10.0.0.1:1025``) to ``logger``
   (``10.0.0.2:5000``) over UDP; opening each packet confirms identical UDP/IPv4
   headers while the underlying channel snapshot updates its gain and delay.

What Changes When the Receiver Moves Away?
------------------------------------------

In the companion ``generated.ini`` study, the receiver pulls away from 150 m to
160 m so that every packet departure lands squarely on a snapshot tick at the
exact same distance in both models. While the analytical model evaluates a
single direct path, the generated dataset takes the first BELLHOP arrival for
delay and sums the powers of two eigenrays.

.. figure:: figures/gain.svg
   :width: 100%
   :alt: Delay increases from 100.667 to 106.190 ms. Analytical power gain falls from 5.11 to 4.70 and generated gain from 0.87 to 0.78, in units of ten to the minus four.

   Each pair represents one departure. Delay agrees to the nearest
   microsecond. The bars share a zero origin. At 1 s the analytical
   gain is about 5.9 times the generated gain.

Both moving runs deliver all three observations, again illustrating why delivery
counts alone mask large differences in received power. Run the two fixed
configurations alongside them to isolate the channel-model difference from node
motion:

.. code-block:: sh

   runs=$(mktemp -d)
   for c in AnalyticFixedReplay GeneratedFixedReplay AnalyticMovingReplay GeneratedMovingReplay; do
       mkdir "$runs/$c"
       inet --release -u Cmdenv -f generated.ini -c "$c" -r 0 --result-dir="$runs/$c" || exit 1
   done
   python3 ../acousticchannels/plot_comparison.py --generated "$runs" --output "$runs/plots"

The :download:`README <../README.md>` explains how to regenerate and validate
the dataset.
