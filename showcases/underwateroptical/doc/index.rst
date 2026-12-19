Optical and Acoustic Transfer on the Same Survey
================================================

An underwater survey vehicle transmits three 16-byte observations to a
stationary logger at 1, 4, and 7 s along the exact same trajectory. Static IP
routes steer all three observations exclusively over either an underwater
optical link or an acoustic link, letting us compare high-rate directional
optics against low-rate omnidirectional acoustics on identical mission geometry.

.. figure:: media/optical-alignment.svg
   :align: center
   :width: 100%
   :alt: The logger lies inside the optical beam at 1 and 7 s and outside it at 4 s.

   Top view of the 20° half-angle beam. The vehicle moves sideways
   without turning. At 4 s the dashed orange line points to the logger.

.. video:: underwateroptical-packets.mp4
   :width: 100%
   :align: center

   ``OpticalBearer``, run 0. The logger decodes samples 0 and 2. The middle
   signal reaches the logger outside the beam and the receiver ignores it.

Why the Faster Link Can Carry Fewer Bytes
-----------------------------------------

An underwater optical transmitter illuminates a narrow cone of half-angle
:math:`\theta`. Slicing that cone perpendicular to the optical axis at an axial
distance :math:`d` yields a circular footprint of radius

.. math::

   r = d \tan\theta.

At :math:`d = 10\text{ m}` with :math:`\theta = 20^\circ`, the beam radius is
only :math:`r = 10 \tan(20^\circ) \approx 3.64\text{ m}`. Reaching a logger
displaced 10 m laterally at that same axial distance would require a
:math:`45^\circ` half-angle—meaning vehicle heading matters just as much as
range.

Geometric alignment is only the first gate. Inside the illuminated cone, water
absorption and scattering attenuate optical power exponentially according to the
Beer–Lambert law alongside geometric spreading,

.. math::

   P_{\mathrm{rx}}(d) \propto \frac{e^{-c d}}{d^2},

where :math:`c` is the water's beam attenuation coefficient. Outside the cone,
however, this line-of-sight model delivers no direct beam to decode at all:
cranking up transmit power cannot recover a misaligned logger, whereas steering
the vehicle back onto axis restores the link immediately.

**Choose the denominator before comparing rates.** During the two pre-declared
optical contact windows (5 s combined), both links deliver 32 bytes—an identical
6.4 B/s. Evaluated across the full 8 s survey, however, the optical bearer still
delivers only 32 bytes (4 B/s), while the slower acoustic bearer captures the
middle 16-byte record as well, reaching 6 B/s. For monitoring missions that
value completeness alongside latency, inspect missing sequence numbers together
with per-packet delay.

Two Interfaces on the Same Pair of Hosts
----------------------------------------

Holding the trajectory identical across both runs isolates bearer physics from
mission timing. Both the ``surveyor`` and ``logger`` hosts carry an optical
interface at index 0 and an acoustic interface at index 1, connected to
``radioMedium`` and ``acousticMedium``, respectively. The IPv4 ``configurator``
places the two bearers on separate subnets, and the application's destination
expression selects the logger address belonging to the chosen interface.

.. figure:: media/qtenv-underwateroptical.png
   :align: center
   :width: 480px
   :alt: Qtenv view of the OpticalAcousticSurvey network showing surveyor, logger, configurator, radioMedium, and acousticMedium.

   The ``OpticalAcousticSurvey`` network in Qtenv. The dual-interface
   ``surveyor`` and ``logger`` nodes sit 10 m apart near the top-left corner,
   sharing the scene with ``configurator``, the optical ``radioMedium``, and
   ``acousticMedium``.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 20-28

Each configuration changes only the destination address for the entire run, so
static routes carry all three observations over the selected MAC. Simply
mounting two radios on a host does not trigger automatic failover from a failed
optical transfer to acoustics. To verify interface isolation, compare
transmission counts on both MACs against application offers: in every run, the
unselected interface must record zero data transmissions.

Working Through the Middle Sample
---------------------------------

Both nodes operate at a fixed depth of 5 m. Initially the surveyor sits at the
horizontal origin while the logger sits 10 m east looking back along the
:math:`x` axis. The mobility trace holds the surveyor stationary, translates it
10 m south, and returns it to the origin; setting ``faceForward = false`` keeps
the optical beam pointing strictly east throughout the lateral excursion.

At 4 s, the separation vector from surveyor to logger is
:math:`(10, -10, 0)\text{ m}`, giving a slant range of
:math:`d = \sqrt{10^2 + (-10)^2} \approx 14.14\text{ m}` and an off-axis angle
of :math:`45^\circ`. Because both the transmitter's beam and the receiver's
field of view have :math:`20^\circ` half-angles, the :math:`45^\circ` offset
violates both angular constraints simultaneously—rotating only the transmitter
toward the logger would still leave the receiver looking away. To test the two
cones independently, widen one half-angle first and then both, and recheck
received power since angular alignment alone does not guarantee sufficient
optical link margin.

For the acoustic link, the extra 4.14 m of path length adds only about 2.76 ms
of propagation time at 1,500 m/s—tiny next to the roughly 170 ms end-to-end
application delay, which is dominated by frame serialization at the configured
10 kbit/s bitrate. A few meters of lateral motion barely perturbs acoustic
timing, whereas it completely breaks optical line of sight.

Notice that the two optical contact intervals (spanning 62.5% of the 8 s survey)
are declared *a priori* from geometry before inspecting packet receipts.
Defining contact windows retroactively from successful deliveries would hide the
very outage this experiment is designed to reveal.

Running the Showcase
--------------------

Enable ``OpticalAcousticComparison`` and run both bearers from
``showcases/underwateroptical``:

.. code-block:: sh

   inet -u Cmdenv -c OpticalBearer -r 0
   inet -u Cmdenv -c AcousticBearer -r 0
   python3 analyze_survey.py --bearer optical 'results/OpticalBearer-#0.vec'
   python3 analyze_survey.py --bearer acoustic 'results/AcousticBearer-#0.vec'

Results
-------

.. list-table::
   :header-rows: 1

   * - Bearer
     - Records delivered
     - Survey goodput
     - Mean delay
   * - Optical
     - 2 of 3
     - 4 B/s
     - 0.632 ms
   * - Acoustic
     - 3 of 3
     - 6 B/s
     - 170.787 ms

At 4 s, the 10 m lateral offset moves the logger outside the optical beam cone
while the omnidirectional acoustic link delivers all three observations. The
analysis script verifies which MAC transmitted each frame and computes goodput
across the full 8 s survey.

Inspecting Optical Survey Packets in Qtenv
------------------------------------------

Run ``OpticalBearer`` in Qtenv to ``20 s`` to inspect the periodic UDP packets
emitted by ``surveyor`` toward ``logger`` across the optical link:

.. figure:: media/qtenv-optical-packets.png
   :align: center
   :width: 92%
   :alt: Live Qtenv capture of OpticalBearer at 20 s showing water-quality-sample-0 through water-quality-sample-6 sent from surveyor (10.0.0.1:1025) to logger (10.0.0.2:5000).

   Live Qtenv view of ``OpticalBearer`` at ``20 s``. The bottom packet log
   lists ``water-quality-sample-0`` through ``water-quality-sample-6`` (events
   ``#19`` to ``#163``, ``10.0.0.1:1025 -> 10.0.0.2:5000``) every 3 s. Inspect
   any row's encapsulation stack to verify whether ``OpticalInterface`` or
   ``AcousticInterface`` carried the UDP datagram.

The :download:`README <../README.md>` explains how contact-window goodput is
calculated.
