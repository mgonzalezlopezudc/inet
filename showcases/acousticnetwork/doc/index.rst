Acoustic ALOHA and CSMA
=======================

In an underwater acoustic channel, sound travels roughly five orders of magnitude
more slowly than radio waves in air. That single physical constraint reshapes
medium access control: even over a modest 150 m link, a packet's propagation
delay is no longer negligible compared to its transmission duration. In this
showcase, two collocated underwater sensors transmit periodic UDP traffic to a
shared receiver 150 m away under ALOHA and carrier sense multiple access (CSMA).
Every paired run holds the geometry, ambient noise, transmit power, offer
interval, and initial source phases identical so that any difference in delivery,
delay, or energy cost stems purely from how each protocol coordinates access.

.. video:: acousticnetwork-packets.mp4
   :width: 100%
   :align: center

   ``Csma``, run 0. The sensors initially alternate, then start together at
   7.190044 s and again at 8.654044 s. Compare the start times at the left.

Draw the intervals at the receiver
----------------------------------

ALOHA lets each source transmit immediately whenever a packet is ready, whereas
CSMA first performs a local check for an idle channel. Regardless of how a
transmitter decides to start, collisions are determined exclusively by what
overlaps **at the receiver**. To predict whether two frames collide, shift each
transmission interval forward by its acoustic propagation delay
:math:`\tau = d / c` before checking for overlap.

A useful way to gauge the severity of propagation delay on any link is the
normalized propagation-to-transmission ratio

.. math::

   \beta = \frac{\tau}{T_{\text{tx}}} = \frac{d}{c \, T_{\text{tx}}},

where :math:`d` is the link range, :math:`c \approx 1{,}500\text{ m/s}` is the
speed of sound in water, and :math:`T_{\text{tx}}` is the frame duration. In
terrestrial Wi-Fi, :math:`\beta` is typically well below :math:`10^{-3}`; here,
with :math:`\tau = 0.1\text{ s}` and a :math:`1\text{ s}` frame, :math:`\beta = 0.1`.

For example, consider two 1 s transmissions starting at 0 s and 0.8 s. After
100 ms of acoustic flight on both paths, the receiver observes them over
0.1–1.1 s and 0.9–1.9 s, creating a 0.2 s overlap. Because both paths share the
same travel time, both intervals shift equally; whether that overlap corrupts
either packet depends on the receiver model and the relative received powers.

.. figure:: figures/overlap.svg
   :width: 100%
   :alt: Each arrival is shifted 100 ms from its send. The sink hears both signals from 0.9 to 1.1 s.

   Worked example with 1 s frames. Reading vertically at any instant shows which
   signals are currently being emitted and which have reached the sink,
   illustrating the 0.2 s arrival overlap calculated above.

Because the two sensors in this experiment are physically collocated, the
inter-sender propagation delay :math:`\tau_{12}` is effectively zero and each
node hears the other almost instantaneously. Under these conditions, CSMA's
carrier check reliably detects an ongoing transmission in time for the second
sender to defer. Separating the sensors by distance :math:`d_{12}` would open a
CSMA **blind window** of duration :math:`\tau_{12} = d_{12} / c`, during which a
second sender could still sense silence even though a competing signal is already
in flight between them.

Periodic traffic introduces an additional subtlety: two sources with the same
period preserve their relative phase from cycle to cycle, so an unlucky pair of
start times can repeat the exact same collision on every period. Pairing the
initial phases across ALOHA and CSMA ensures a controlled comparison, whereas
analytical formulas derived for independent memoryless (Poisson) arrivals would
miss this phase-locked repetition.

The two-source experiment
-------------------------

The ``SharedChannel`` network consists of two UDP sources, a single sink, and
one shared acoustic medium. Although the source icons are offset slightly in the
NED display for visual clarity, both mobility modules place the sensors at the
exact same physical coordinates, 150 m from the receiver. Equalizing both path
lengths prevents either source from gaining an arrival-time or power advantage
solely by being closer to the sink.

.. figure:: media/qtenv-acousticnetwork.png
   :align: center
   :width: 90%
   :alt: Qtenv view of the SharedChannel network showing collocated sensorA and sensorB at upper left, sink at top center, radioMedium, and configurator.

   Qtenv view of the ``SharedChannel`` topology. ``sensorA`` and ``sensorB``
   sit on the seabed 150 m from the surface buoy ``sink``, sharing a single
   ``radioMedium``.

Each application generates a 72-byte payload, to which IP and UDP add 28 bytes.
The ALOHA profile prepends a 23-byte MAC header, while the CSMA profile uses a
17-byte header and a 4-byte frame check sequence; both share the same physical
header and preamble. At 1,000 bit/s, that two-byte length difference amounts to
only 16 ms—negligible compared to the behavioral difference in *when* a frame is
permitted to start.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 46-54

Tracing the first packet through the MAC queue highlights the trade-off between
the two protocols. Under immediate ALOHA access, a newly arriving frame can
collide with and destroy an ongoing reception at the sink. Under CSMA, the
second source defers upon sensing a busy medium and contends again once the
channel clears. Deferral trades queueing delay for a higher probability of
clean reception, though the waiting application continues generating its next
periodic observation on schedule regardless of backlog.

Inspecting the Acoustic UDP Frames in Qtenv
-------------------------------------------

Run ``Csma`` in Qtenv until ``14 s`` to observe a full sequence of acoustic
UDP frames in flight alongside their protocol entries in the bottom packet log:

.. figure:: media/qtenv-acoustic-packet.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of Csma at 14 s showing UdpBasicAppData-4 through UdpBasicAppData-6 from sensorA and sensorB propagating to sink and the peer sensor.

   Live Qtenv view of ``Csma`` at ``14 s``. The packet log displays multiple
   back-to-back frames (``UdpBasicAppData-4`` through ``UdpBasicAppData-6``,
   events ``#128`` to ``#177``) from ``sensorA`` (``10.0.0.1``) and ``sensorB``
   (``10.0.0.2``) addressed to ``sink`` (``10.0.0.3:5000``). Because
   ``AcousticRadioMedium`` is a shared broadcast medium, each transmission
   generates two reception rows—one at ``sink`` and one overheard by the peer
   sensor, driving CSMA deferral.

Inspecting ``UdpBasicAppData-0`` in Qtenv's packet inspector exposes the exact
encapsulation stack that produces the 1.180 s acoustic airtime at 1,000 bit/s:
a 12-byte physical header (plus 0.100 s preamble), the MAC header (23 B for
ALOHA or 17 B + 4 B FCS for CSMA), a 20-byte ``Ipv4Header``
(``10.0.0.1 -> sink``), an 8-byte ``UdpHeader``, and the 72-byte application
payload.

Estimate saturation before running
----------------------------------

Before running a single simulation, a quick channel-utilization budget reveals
where the network must saturate. Including the physical header and preamble, one
ALOHA frame occupies :math:`T_{\text{tx}} = 1.18\text{ s}` of airtime. With two
sources each offering one packet every :math:`T` seconds, the normalized offered
channel load is

.. math::

   G = \frac{2 \, T_{\text{tx}}}{T} = \frac{2 \times 1.18\text{ s}}{T}.

At :math:`T = 5\text{ s}`, :math:`G = 0.472`, leaving ample slack for
contention-free scheduling. At :math:`T = 2\text{ s}`, however,
:math:`G = 1.18 > 1`: even an oracle schedule cannot sustain that offered rate
indefinitely on a single channel at this frame duration. CSMA can eliminate
avoidable overlap, but it cannot manufacture extra channel time.

Each source draws its first send time uniformly between 1 and 3 s from its own
dedicated random stream, ensuring that extra random draws inside CSMA's backoff
logic never perturb the application arrival process. Each of the three offer
intervals is repeated ten times per MAC profile. Traffic generation stops at
90 s while the simulation continues until 120 s, providing a 30 s drain window
so that queued frames can finish transmitting; stopping measurement the instant
generation ends would underestimate delivery for any protocol that buffers
packets.

Evaluate the results in order: start with the delivery fraction to see how much
of the offered workload reaches the sink, and then examine end-to-end delay and
energy per delivered byte. Whenever a run achieves zero deliveries, the
denominator of energy per delivered byte is zero—keep that outage visible in the
delivery plot even though delay and energy per byte cannot be averaged for that
run.

Running the Showcase
--------------------

Enable ``AcousticNetworkingShowcases`` and run from
``showcases/acousticnetwork``. The analysis script requires Matplotlib and
SciPy.

.. code-block:: sh

   inet --debug -u Cmdenv -c Aloha -r 0..29
   inet --debug -u Cmdenv -c Csma -r 0..29
   python3 analyze.py results --output analysis

Results
-------

.. figure:: media/csma-delivery.svg
   :align: center
   :width: 100%
   :alt: CSMA delivers a larger share of packets at all three offer intervals.

   Means and 95% Student-t confidence intervals across ten runs per setting. The
   two widest intervals extend below zero because the symmetric Student-t
   formula does not clamp bounds to the :math:`[0, 1]` range of a ratio.

At the 5 s offer interval, the mean delivery ratio is 0.30 for ALOHA and 1.00
for CSMA across ten runs per MAC. Under overload at the 2 s interval, mean
delivery falls to approximately 0.004 for ALOHA while CSMA still delivers 0.682
of the offered packets. The summary reports 95% Student-t intervals across runs,
with delay and energy per delivered byte left undefined in runs that record no
deliveries.

For the complete set of measurements and analysis details, see the
:download:`README <../README.md>`.
