Optical and Acoustic Transfer on the Same Survey
================================================

A survey vehicle sends three 16-byte observations to a logger at 1, 4 and
7 s. Both runs follow the same track. Static routes select either the
optical or acoustic interface for every observation.

.. figure:: media/optical-alignment.svg
   :align: center
   :width: 100%
   :alt: The logger lies inside the optical beam at 1 and 7 s and outside it at 4 s.

   Top view of the 20° half-angle beam. The vehicle moves sideways
   without turning. At 4 s the dashed orange line points to the logger.

Why the faster link can carry fewer bytes
-----------------------------------------

A directional transmitter illuminates a cone. Imagine cutting that
cone with a plane perpendicular to the beam axis. At an axial
distance of 10 m its radius is 10 × tan(20°), about 3.64 m. A logger
10 m to the side would require a 45° half-angle at that distance.
The vehicle's orientation therefore matters as much as its position.

Alignment is only the first test. Inside the cone, spreading and
attenuation in water reduce the power available at the aperture.
Outside it, this model has no direct beam to decode. Raising the
transmitter power alone cannot bring the logger back inside the cone.
Turning the vehicle toward the logger would change the geometry.

**Choose the denominator before comparing rates.** During the two
declared contact windows, a total of 5 s, both links deliver 32 bytes.
That gives 6.4 B/s for each. Across the whole 8 s survey the optical
link still delivers 32 bytes, or 4 B/s. The acoustic link adds the
middle 16 bytes, reaching 6 B/s. For a monitoring application that
needs every sample, check the missing sequence alongside the delay
of successful transfers.

Two interfaces on the same pair of hosts
----------------------------------------

The important control in this comparison is the trajectory. The
survey vehicle and logger each have an optical interface at index 0
and an acoustic one at index 1. The IP configurator assigns them to
different subnets. The destination expression selects the address
on the logger that belongs to the intended link.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 20-28

The configuration changes one destination for the whole run. Static
routes carry all three reports through the selected MAC. A dual-radio
host by itself will not retry an unsuccessful optical report on the
other link. To verify the path, compare the number of transmissions
on both interfaces with the application offers. For each run the
unused interface should have zero data transmissions.

Work through the middle sample
------------------------------

Both nodes are at a depth of 5 m. Initially the surveyor is at the
origin in the horizontal plane. The logger is 10 m east and looks
back along the x axis. The trace holds the surveyor in place, moves
it 10 m south and returns it to its original position. Its mobility
setting ``faceForward = false`` keeps the optical axis fixed during
that lateral motion.

At 4 s the separation vector from vehicle to logger is (10, −10, 0) m.
Its length is about 14.14 m. Both the outgoing beam and the incoming
field of view have half-angles of 20°. The 45° offset fails both
tests. Turning just the transmitter toward the logger would still
leave the receiver looking in the wrong direction. To test alignment
independently, widen only one angle, then both. Check received power
again because angular admission alone cannot guarantee decoding.

The extra 4.14 m lengthens the acoustic flight by about 2.76 ms at
1,500 m/s. Compare that with the roughly 170 ms application delay.
Most of that delay comes from getting a complete frame onto the
channel at the configured 10 kbit/s. Changing the distance by a
few meters has a much smaller effect on this measurement than
changing the available line of sight has on optical delivery.

The two contact intervals are specified before examining the receipts.
Their combined length is 62.5% of the eight-second experiment.
Defining them afterward from successful packets would conceal precisely
the failure this comparison is designed to expose.

Running the Showcase
--------------------

Enable ``OpticalAcousticComparison`` and run from
``showcases/underwateroptical``.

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

At 4 s a 10 m lateral offset takes the logger outside the optical beam.
The acoustic link still delivers that observation. The analyzer checks
which MAC transmitted and measures goodput over the full 8 s survey.

The README explains how contact-window goodput is calculated.
:download:`README <../README.md>`
