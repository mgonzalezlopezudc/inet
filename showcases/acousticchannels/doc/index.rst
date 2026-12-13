Imported Acoustic Channel Snapshots
===================================

A stationary sensor sends three packets to a buoy 150 m above it. The
analytical control uses direct-path propagation and attenuation. The
imported control uses synthetic delay and power-gain snapshots for the
same geometry.

What does one channel snapshot represent?
-----------------------------------------

Imagine sending a short pulse from the sensor. The first detectable
arrival tells us how long the trip took. The fraction of transmitted
power reaching the receiver tells us how weak the signal became.
Those are separate properties of a link. A replay file can change
either of them while both endpoints stay still.

For a straight path of 150 m at 1,500 m/s, the travel time is
150 / 1,500 = 0.100 s. A delay of 120 ms would correspond to 180 m
at that same speed. Treat this as an *equivalent path length*. The
snapshot supplies the extra 20 ms directly. The sensor has not moved
30 m on the map.

Loss is expressed as a positive number of decibels. Subtract the old
loss from the new one and convert the difference back to a power
factor. An increase of 3.010 dB gives 10 raised to −3.010 / 10, or
roughly one half. With a fixed noise floor the available margin drops
by the same 3.010 dB.

**Try a boundary case.** Compare two departures just before and just
after the snapshot change. A packet already in flight keeps the
selected channel. Match each arrival to its departure before assigning
it to a row in the file.

Replaying the same transmission twice
-------------------------------------

Suppose a propagation program has already calculated the channel for
a pair of instruments. Repeating that expensive calculation for each
packet may be unnecessary. Instead we can give INET the resulting
link properties, provided we know which pair and which instant each
row describes. The analytical run supplies a reference that is simple
enough to calculate by hand.

The network has a packet source, a transmitting radio and a receiving
radio connected to a sink. The source sends at 1, 6 and 11 s. Both
configurations use a 1 µW transmitter and 1 pW of in-band background
noise. There is no competing transmission. This last condition is
important because it lets us work backward from the recorded minimum
SNIR to a power gain.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 6-16

``ImportedReplay`` inherits the endpoint setup from the time-indexed
example and selects the synthetic dataset. The analytical control uses
the same network with ``AcousticRadioMedium``. It computes geometric
spreading, frequency-dependent absorption using the Thorp model and
delay from distance. In the imported run the table already supplies
the effective gain. Applying a second spreading loss would count the
trip through the water twice.

Recover gain from an observed packet
------------------------------------

Write G for the fraction of transmitted power that arrives. During
an isolated constant-power frame, the linear SNIR is G times transmit
power divided by noise power. Rearranging gives G = SNIR × 10⁻⁶ in
this experiment. For example, a linear ratio of 90 gives a gain of
0.000090 and a loss of about 40.46 dB. Halving that ratio should
move the loss marker up about 3 dB.

To check the recording, match the start of transmission to the start
of reception using the transmission identifier. Then check the
sequence at the sink. These tests are complementary. The medium can
deliver a signal to the antenna even if the receiver rejects the
packet. The delay spread stored in a snapshot describes dispersion
of the underlying paths. This replay uses an effective signal and
does not extend its duration by that spread.

For a new dataset, begin with a single stationary link of known delay.
Check units, endpoint names and the sign of the gain before introducing
motion. The :doc:`mobile experiment <../../acousticmobilereplay/doc/index>`
adds a second consistency check by comparing positions at each send.

Running the Showcase
--------------------

Enable ``AcousticChannelImportExamples``. Run from
``showcases/acousticchannels`` with the debug INET library and a Python
environment that provides the OMNeT++ result API and Matplotlib.

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in AnalyticReplay ImportedReplay; do
       inet --debug -u Cmdenv -c "$config" -r 0 --result-dir="$result_dir" || exit 1
   done
   python plot_comparison.py "$result_dir" "$result_dir"

Results
-------

.. figure:: media/comparison.png
   :align: center
   :width: 100%
   :alt: Imported delay and loss increase at the third departure.

   The dashed line marks the snapshot change. At 1 s and 6 s, the two
   delay markers coincide even though the power losses differ.

All six observations arrived. Analytical delay remained 100 ms. Imported
delay changed from 100 ms to 120 ms for the third departure after the
10 s snapshot change. Imported loss rose from 40.458 dB to 43.468 dB.
The prescribed table accounts for both changes.

The README describes the calculation and links to the source data.
:download:`README <../README.md>`
