What Does One Acoustic Report Cost?
====================================

A sensor can send a 72-byte observation in one packet or split it
into two 36-byte updates. The buoy receives the same number of useful
bytes either way. Should the battery last equally long?

In this experiment we measure the electrical cost at both ends of a
150 m link. Start with two modems listening in silence. Add one
report, then split it in two. Keeping the experiment at five seconds
makes the cost of listening visible even in the run without traffic.

.. figure:: budget.svg
   :width: 100%
   :alt: Sensor energy increases from 0.5000 J while listening to 1.5620 J with one frame and 2.1056 J with two. The buoy uses less energy in both active runs.

   Each bar starts with the energy needed to listen for five seconds.
   The colored extension measures the extra energy of transmitting or
   receiving instead of listening.

Where the watts go
------------------

Two powers appear in the model. The acoustic signal power enters the
propagation calculation. It determines how much signal can reach the
hydrophone after spreading and absorption. Electrical power is drawn
from storage on the node. It includes the cost assigned to keeping the
modem ready, processing a reception and driving a transmission.

The configured transmitter radiates 1 µW into the acoustic model
while the electrical consumer draws 1 W during transmission. Treat
these as independent synthetic settings. Changing the link budget
alone will not change the consumer's table of power levels. A radio
that remains on draws 0.1 W while listening and 0.2 W while receiving
a frame in this experiment.

Power is energy per unit time. To recover energy in joules, multiply
each state duration in seconds by its power in watts and sum the
products. An equivalent calculation starts with five seconds at the
idle power and adds the difference whenever the state changes. The
silent control therefore costs 5 × 0.1 = 0.5 J at each node.

Count the bytes on the channel
------------------------------

Open ``examples/acousticenergy/omnetpp.ini``. The sensor runs
``UdpBasicApp`` and the buoy runs ``UdpSink``. Each host has one
``AcousticInterface``. ``GlobalArp`` supplies address resolution so
the first report can leave without another exchange. The stations
are fixed, and the only application traffic travels toward the buoy.

Follow the 72 bytes down the protocol stack. UDP and IPv4 add 28
bytes. The MAC adds 23 and the physical layer adds another 12. That
puts 135 bytes on the link. At 1,000 bit/s the bits occupy 1.080 s.
The preamble adds 0.100 s. Starting at 1 s, the sensor therefore
transmits until 2.180 s. At 1,500 m/s the buoy receives from 1.100
to 2.280 s. Both active periods last 1.180 s.

The sensor's extra cost over listening is 1.180 × (1 − 0.1) =
1.062 J. The buoy's extra cost is only 1.180 × (0.2 − 0.1) =
0.118 J. Notice that the 100 ms travel time shifts the buoy's
active interval. It does not extend it.

Now split the report. Each packet carries 36 + 63 = 99 bytes and
occupies 0.100 + 792 / 1,000 = 0.892 s. Together they occupy 1.784 s.
The additional 0.604 s buys a second preamble and another set of
headers. Predict the extra joules at each endpoint before running.

Run the three cases
-------------------

Enable ``AcousticNetworkingEnergyExamples`` and its dependencies,
including Power. Build INET and work in ``showcases/acousticenergy``.
The configuration inherits the example's radio and power settings.
The first control removes the sensor application. The last case
sends at 1 and 3 s, leaving time for both receptions to finish.

.. literalinclude:: ../omnetpp.ini
   :language: ini

.. code-block:: sh

   for c in Listening OneReport TwoReports; do
       inet --release -u Cmdenv -c "$c" -r 0 || exit 1
   done
   opp_scavetool query -l -T s -f 'name =~ "powerConsumption:timeavg" OR name =~ "packetReceived:count"' results/*.sca

With Matplotlib installed, run ``python3 plot.py results budget.svg``
to check the delivery counts and energy against the state durations
and regenerate the chart.

Select the two ``energyStorage`` modules and the buoy's application.
``StateBasedEpEnergyConsumer`` changes its draw as the radio moves
between states. ``SimpleEpEnergyStorage`` tracks the total demand.
The time average weights every level by its duration. Multiplying
it by 5 s includes the idle tail after the last packet. Taking an
ordinary average of the vector samples would instead give more
weight to intervals containing frequent changes.

Compare the results
-------------------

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

The sensor spends 0.5436 J more when the report is split, about 35%
of its one-report budget. At the buoy the difference is 0.0604 J.
Both runs deliver 72 useful bytes. Subtract the silent control and
divide by 72 to get about 16.4 and 24.8 mJ per delivered byte for
the pair above idle.

**Try changing the observation period.** Extend the run to 10 s
without changing the application stop times. Each node should spend
another 0.5 J listening. Its average power can fall while total energy
rises. If the instrument sleeps between reports, its wake-up time
and sleep power would require a different model.

There is also a reason to consider smaller reports. In a lossy link,
one damaged long frame can cost the entire observation. The current
run has no competing sender and both transfers succeed. Continue with
:doc:`../../acousticnetwork/doc/index` to see what happens when
another sensor starts transmitting.
