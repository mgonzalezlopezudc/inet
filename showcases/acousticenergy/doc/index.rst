What Does One Acoustic Report Cost?
===================================

A seabed sensor can transmit a 72-byte observation in a single packet or split
it into two 36-byte updates. Either way, the surface buoy receives the exact
same 72 bytes of useful data—so should the battery last equally long?

This showcase measures the electrical energy consumed at both ends of a 150 m
underwater acoustic link across three five-second scenarios: an idle control
where both modems merely listen, a single 72-byte report, and two 36-byte
reports. Keeping the observation window fixed at five seconds makes the baseline
cost of idle listening immediately visible alongside the active transmission and
reception overhead.

.. figure:: budget.svg
   :width: 100%
   :alt: Sensor energy increases from 0.5000 J while listening to 1.5620 J with one frame and 2.1056 J with two. The buoy uses less energy in both active runs.

   Each bar starts with the energy needed to listen for five seconds.
   The colored extension measures the extra energy of transmitting or
   receiving instead of listening.

.. video:: acousticenergy-packets.mp4
   :width: 100%
   :align: center

   ``TwoReports``, run 0. Two 36-byte reports each occupy the transmitter for
   892 ms. Count how often the buoy must receive the framing overhead.

Where the Watts Go
------------------

Two distinct notions of power appear in the simulation model. *Acoustic signal
power* enters the physical propagation calculation and determines how much
energy survives spreading and absorption to reach the hydrophone. *Electrical
power* is drawn from the node's battery to keep the modem awake, decode incoming
frames, and drive the transducer during transmission.

Here the transmitter radiates 1 µW into the acoustic channel while its
electrical energy consumer draws 1 W during transmission. Treat these as
independent synthetic parameters: adjusting the acoustic link budget alone does
not alter the consumer's state power table. In this experiment, a powered radio
draws :math:`P_{\mathrm{idle}} = 0.1\text{ W}` while listening,
:math:`P_{\mathrm{rx}} = 0.2\text{ W}` while receiving, and
:math:`P_{\mathrm{tx}} = 1\text{ W}` while transmitting.

Because electrical power is the rate of energy expenditure, total energy over a
window of duration :math:`T` is the sum of each operating state's power
multiplied by its duration:

.. math::

   E = P_{\mathrm{idle}} T_{\mathrm{idle}}
     + P_{\mathrm{tx}} T_{\mathrm{tx}}
     + P_{\mathrm{rx}} T_{\mathrm{rx}}
     = P_{\mathrm{idle}} T
     + (P_{\mathrm{tx}} - P_{\mathrm{idle}})\,T_{\mathrm{tx}}
     + (P_{\mathrm{rx}} - P_{\mathrm{idle}})\,T_{\mathrm{rx}}.

The second form separates the baseline listening floor from the incremental cost
of active communication. In the silent control, each node spends the entire 5 s
window listening, consuming :math:`5\text{ s} \times 0.1\text{ W} = 0.5\text{ J}`.

Counting the Bytes on the Channel
---------------------------------

Open ``examples/acousticenergy/omnetpp.ini`` to inspect the protocol stack. The
sensor runs ``UdpBasicApp`` and the buoy runs ``UdpSink``, each attached to an
``AcousticInterface``. ``GlobalArp`` resolves addresses statically so that the
first observation leaves immediately without an extra control exchange. Both
nodes remain stationary and all application traffic flows toward the buoy.

Tracing the 72-byte payload down the stack reveals the true on-air footprint:
UDP and IPv4 add 28 bytes, the MAC header adds 23 bytes, and the physical layer
adds 12 bytes—a fixed 63-byte framing overhead per packet. A single report
therefore places :math:`72 + 63 = 135\text{ bytes}` on the link. At a bitrate of
:math:`R = 1{,}000\text{ bit/s}` with a preamble duration of
:math:`T_{\mathrm{preamble}} = 0.100\text{ s}`, the frame's on-air duration is

.. math::

   T_{\mathrm{frame}} = T_{\mathrm{preamble}} + \frac{8 L_{\mathrm{total}}}{R}
   = 0.100 + \frac{8 \times 135}{1{,}000} = 1.180\text{ s}.

Starting at 1 s, the sensor transmits until 2.180 s. At a sound speed of
1,500 m/s over the 150 m path, the 100 ms propagation delay shifts the buoy's
reception window to 1.100–2.280 s without extending its 1.180 s duration. Using
the incremental energy formula above, the sensor spends an extra
:math:`1.180 \times (1 - 0.1) = 1.062\text{ J}` above listening, whereas the
buoy spends only :math:`1.180 \times (0.2 - 0.1) = 0.118\text{ J}`.

Splitting the observation into two 36-byte reports doubles the framing and
preamble overhead. Each packet now carries :math:`36 + 63 = 99\text{ bytes}` and
occupies :math:`0.100 + 792 / 1{,}000 = 0.892\text{ s}`, for a combined active
duration of 1.784 s. That additional 0.604 s of channel occupancy buys nothing
except a second preamble and a second set of protocol headers. Predict the extra
joules required at each endpoint before running the simulations.

Running the Three Cases
-----------------------

Enable ``AcousticNetworkingEnergyExamples`` along with its dependencies
(including Power), build INET, and work from ``showcases/acousticenergy``. The
configuration inherits the example's radio and power models: ``Listening``
removes the sensor application, while ``TwoReports`` transmits at 1 and 3 s so
both receptions complete cleanly within the 5 s window.

.. literalinclude:: ../omnetpp.ini
   :language: ini

.. code-block:: sh

   for c in Listening OneReport TwoReports; do
       inet --release -u Cmdenv -c "$c" -r 0 || exit 1
   done
   opp_scavetool query -l -T s -f 'name =~ "powerConsumption:timeavg" OR name =~ "packetReceived:count"' results/*.sca

With Matplotlib installed, run ``python3 plot.py results budget.svg`` to verify
delivery counts and energy totals against the state durations and regenerate the
figure.

When inspecting scalars, select the two ``energyStorage`` modules and the buoy's
application. ``StateBasedEpEnergyConsumer`` adjusts power draw whenever the
radio changes state, while ``SimpleEpEnergyStorage`` integrates the cumulative
demand. Note that the recorded time average, :math:`\bar{P} = E / T`, weights
each power level by its exact duration; multiplying it by 5 s properly accounts
for the idle tail after the final packet, whereas taking an unweighted average
of vector samples would bias the result toward intervals with frequent state
transitions.

Comparing the Results
---------------------

.. list-table::
   :header-rows: 1

   * - Run
     - Packets at buoy
     - Sensor mean
     - Buoy mean
     - Pair energy
   * - ``Listening``
     - 0
     - 0.10000 W
     - 0.10000 W
     - 1.0000 J
   * - ``OneReport``
     - 1
     - 0.31240 W
     - 0.12360 W
     - 2.1800 J
   * - ``TwoReports``
     - 2
     - 0.42112 W
     - 0.13568 W
     - 2.7840 J

Splitting the 72-byte report costs the sensor an additional 0.5436 J—about 35%
of its entire one-report budget—and adds 0.0604 J at the buoy. Subtracting the
1.0000 J silent control from the pair energy and dividing by 72 delivered bytes
yields roughly 16.4 mJ/byte for a single packet versus 24.8 mJ/byte when split
in two.

**Try changing the observation period.** Extend the simulation to 10 s without
changing the application stop times: each node will spend an extra 0.5 J
listening, causing its time-averaged power to drop even as total energy rises.
If an instrument instead duty-cycles into sleep mode between reports, its
sleep power and wake-up latency require a dedicated power model.

Still, smaller packets have a real operational role. Over a noisy or contested
channel, losing a single long frame forfeits the entire observation. Here both
transfers succeed without contention; continue with
:doc:`../../acousticnetwork/doc/index` to see what happens when a second sensor
starts transmitting on the same medium.
