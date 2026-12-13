.. _ug:cha:acoustic:

Acoustic and optical links
==========================

A 72-byte UDP payload can occupy an underwater transmitter for more than a
second. A receiver 150 m away then needs another tenth of a second to see the
last bit. Changing water depth can change the second interval without
changing the first. Start by predicting both times, then choose the level of
detail needed for reception.

.. figure:: maritime/airtime.svg
   :width: 100%
   :alt: A 1.18 s transmission starts at 1 s. The receiver sees the same interval 100 ms later.

   The leading and trailing edges cross the same path. A half-duplex
   sensor can finish sending before the buoy has finished receiving.

Assemble a packet link
----------------------

Enable ``Acoustic`` for propagation, ``AcousticThreshold`` for threshold
reception and ``AcousticNetworking`` for the network interface. With
``AcousticNetworkingExamples`` enabled, run ``PointToPoint`` in
``examples/acousticnetwork``. Run 0 uses :ned:`AcousticInterface` and run 1
uses :ned:`AcousticCsmaInterface`. Both stations need a route and compatible
radios on the same :ned:`AcousticRadioMedium`. The example uses global
address resolution to isolate the data exchange.

These settings illustrate the two interfaces of a **pair of hosts**, each
with one wireless interface. They assume the host names and topology of the
point-to-point example.

.. code-block:: ini

   **.numWlanInterfaces = 1
   **.wlan[0].typename = "AcousticInterface"
   **.wlan[0].bitrate = 1000bps
   **.wlan[0].centerFrequency = 11520Hz
   **.wlan[0].bandwidth = 4160Hz
   *.radioMedium.propagation.propagationSpeed = 1500mps
   *.radioMedium.mediumLimitCache.maxTransmissionDuration = 4s
   *.radioMedium.backgroundNoise.power = -100dBm

At the default interface settings, add 8 bytes of UDP, 20 of IPv4, 23 of MAC
and 12 of physical header to the 72 bytes. The 135 bytes take 1.080 s at
1,000 bit/s. The preamble adds 0.100 s. A packet starting at 1 s should
finish arriving at 2.280 s on an idle 150 m path. When lowering the rate or
increasing the frame size, check that the maximum transmission duration still
bounds the longest frame.

Electrical energy
~~~~~~~~~~~~~~~~~

Enable ``AcousticNetworkingEnergyExamples`` and run ``Listening``,
``OneReport`` and ``TwoReports`` in ``showcases/acousticenergy``. The same 72
useful bytes travel in one or two packets. Over the five-second observation
window the sensor consumes 0.5000, 1.5620 and 2.1056 J respectively. For one
report, replacing 1.18 s of 0.1 W listening with 1 W transmission adds 1.062
J. Splitting the payload repeats framing and preamble costs.

Multiply the time-average electrical power by the measurement interval. The
transmitter's signal power belongs to the propagation calculation. Using that
value as the battery draw would miss the electronics and the time spent
listening.

Choose a channel model
----------------------

**Analytical path.** :ned:`AcousticPathLoss` combines geometric spreading
with frequency-dependent Thorp absorption along a direct path. With
``referenceDistance = 1m`` and ``spreadingFactor = 1.5``, increasing the
range from 10 to 100 m adds 15 dB of spreading loss plus absorption over
the extra 90 m. Use frequencies above a few hundred hertz for this
empirical approximation.

Start in ``showcases/acoustic``. Compare ``FixedNoise`` with
``AmbientNoise`` to change the background spectrum. Compare
``CenterFrequency`` with ``FrequencyResolved`` to change how absorption is
evaluated over a 4.16 kHz band. The dimensional model integrates signal,
interference and noise over time and frequency. The two pairs have
different link budgets. Keep the comparison within each
pair.

**Imported stationary path.** Enable ``AcousticChannelImport`` and
``AcousticChannelImportExamples``. Run ``TimeIndexedChannel`` in
``examples/acousticchannels``. The file maps ordered endpoint pairs to gain
and delay at specified times and frequencies. ``endpointBindings`` maps
dataset IDs to radios. Include every endpoint, even a silent receiver. The
three departures at 1, 6 and 11 s see delays of 100, 100 and 120 ms.
Inspect the selected snapshot before changing transmit
power.

**Moving endpoints.** Enable ``MobileAcousticReplayShowcase``. In
``showcases/acousticmobilereplay`` compare ``Analytical`` with
``Imported``. For a solver-generated comparison use ``generated.ini`` and
``GeneratedMovingReplay``. Use the matching trajectory files. A held
channel snapshot can remain constant while the endpoints move. Shorten the
snapshot interval to test the effect of this
approximation.

The :docs:`BELLHOP exercise <showcases/underwater/bellhop/doc/index.html>`
includes a prepared two-endpoint dataset and an optional regeneration
procedure. The first arrival represents transit time. The recorded delay
spread summarizes the arrival distribution. Replay does not synthesize a
modem waveform from the individual arrivals.

Choose a reception model
------------------------

* For a sensitivity and interference experiment, use the dimensional
  threshold receiver. Check that the received band overlaps the listening
  band before adjusting a threshold.
* For a fixed service duration, select ``AcousticModemTiming`` and run
  ``Quiet`` in ``showcases/acousticmodems``. The 32-byte service takes
  3.9 s. The cycle initiation interval is outside that packet duration.
  A timing reference alone says nothing about the error probability.
* For sampled packet errors use ``AcousticPer`` with a compatible profile
  and table. ``AcousticChannelImportPer`` combines imported channels
  with the table-driven receiver through :ned:`ImportedAcousticPerMedium`.
  Check the frame length, center frequency, bandwidth, signal statistic
  and profile ID together. A table for mean signal quality and a table
  for the minimum over a frame answer different questions.

With ``AcousticPerValidation`` enabled, run ``SyntheticPer01`` from
``tests/validation/acoustic``. Divide ``PER failures`` by ``PER attempts`` on
``receiver.receiver``. In run 0, seed 42, there are 1,022 failures in 10,000
attempts. A signal excluded before an attempt contributes to neither count.
Compare the :docs:`three synthetic profiles
<showcases/underwater/reception/doc/index.html>` before substituting a
measured table.

Point an optical link
---------------------

The ``OpticalPathLoss`` feature describes the direct beam. ``OpticalRadio``
adds packet transmission and reception, and ``OpticalNetworking`` supplies
:ned:`OpticalInterface`. Start with ``Survey`` in
``examples/underwateroptical`` using ``OpticalNetworkingExamples``. For a
matched comparison enable ``OpticalAcousticComparison`` and run
``OpticalBearer`` and ``AcousticBearer`` in ``showcases/underwateroptical``.

.. figure:: maritime/beam.svg
   :width: 100%
   :alt: A receiver inside the transmitter beam can still face away from the source.

   Check two angles. The beam must illuminate the aperture and the
   receiver must face the arriving light. Both tests use the modeled
   orientations.

At 10 m along a beam of half-angle 20°, the radius is about 3.64 m. A
receiver displaced 5 m sideways is outside that cone. Extra power cannot
correct the geometry. Once aligned, check the aperture area, extinction
coefficient and sensitivity. When both radios are present, assign separate
media and verify the selected route. Otherwise a successful UDP arrival may
have used the other interface.

Continue with :doc:`ch-underwater` for access and forwarding, or
:doc:`ch-janus` for the JANUS baseline service.
