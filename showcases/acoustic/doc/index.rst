Analytical Acoustic Links
=========================

Can two underwater links have the same loss at the center frequency
and still deliver different amounts of signal power? Imagine dividing
a receiver's passband into narrow strips. The sound in each strip
travels the same distance, but the water absorbs some frequencies
more strongly than others.

Send one packet along a direct path. First change the background
noise spectrum and watch the receiver's estimate of signal quality.
Then keep the noise fixed and compare two ways to calculate the
power reaching the end of a 10 km path across a 4.16 kHz band.

Why does the bandwidth matter?
------------------------------

A hydrophone picks up the wanted signal along with background noise.
Write their received powers as S and N and the power from other
transmissions as I. The signal-to-noise-and-interference ratio (SNIR)
is S / (N + I). Add powers in watts before converting a ratio to
decibels with 10 log₁₀. Here there is only one transmitter, so I is zero.

A noise spectrum gives power **per unit bandwidth**. For flat noise,
doubling the admitted bandwidth doubles N. If all the signal was already
in the original band, that costs about 3 dB of SNIR. For a sloping
spectrum, add up the contributions of narrow frequency strips, each
weighted by its width. This is why a noise value at one frequency
cannot describe every receiver.

The signal undergoes a similar calculation. Spreading distributes
energy over a growing area. Absorption removes energy at a rate that
depends on frequency. Over 10 km even a small difference in loss per
kilometer accumulates. Applying a single center-frequency loss to every
strip can hide a strong contribution from one edge of the band.

**Before running**, predict which measurement will reveal the difference
if both packets clear the decoding threshold. The two attenuation bars
below differ by 3.14 dB, a factor of about 2.06 in the reported linear
ratio. A success counter gives exactly the same value in both runs.

Building the link budget in INET
--------------------------------

Imagine selecting a hydrophone for a seabed instrument. One specification
gives its operating band and another gives the noise spectrum at the
deployment site. To decide whether a report can be heard, we need to know
how much of the transmitted signal survives in *that same band*. The
experiment deliberately removes the complications of channel access,
retransmission and queueing.

Open ``AcousticComparison.ned``. An active source feeds a transmitting
``GenericRadio`` and a second radio feeds a passive sink. The antenna
positions come from two stationary mobility modules. ``AcousticRadioMedium``
connects the radios through the simulated water. The source offers one
14-bit abstract packet. Its small size is convenient because we are
studying a signal rather than the contents of a network frame.

A dimensional signal describes power as a function of time and frequency.
This lets the receiver admit only the power within its listening band.
The two radios must agree on the center frequency and bandwidth to make
a fair comparison. In the first pair they use 12 kHz and a bandwidth of
1 kHz at a range of 1 km. Only the model of the background changes.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 30-37

The fixed reference spreads a constant power density over frequency.
The ambient model computes a spectrum using the specified wind speed
and shipping activity. Do not interpret the word *ambient* as a promise
of higher noise. A spectrum can lie above the reference at one frequency
and below it at another. Here the signal is unchanged, so the 5.38 dB
improvement corresponds to about 3.45 times less effective noise.

Testing the loss model separately
---------------------------------

The second pair moves the receiver to 10 km and uses a 1 W source.
The 4.16 kHz band spans 42.92 to 47.08 kHz. Suppose the low end
experiences less absorption than the high end. The stronger end can
contribute disproportionately to the power sum. Averaging the two
losses in decibels first would give a different answer.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 49-52

The last setting makes the model evaluate attenuation across ten
frequency intervals. Compare the mean SNIR within each pair. A
comparison of the first and last bars would mix changes in distance,
power, frequency, bandwidth and noise.

In Qtenv expand the two radios and follow the first transmission.
At the configured sound speed, the corresponding signal edges should
be separated by about 0.67 s at 1 km and 6.67 s at 10 km. Check
the duration of the reception independently. A longer propagation
time delays the packet even if the radio uses exactly the same rate.

Running the Showcase
--------------------

Enable ``AcousticAnalyticalExamples`` and run from ``showcases/acoustic``.

.. code-block:: sh

   for config in FixedNoise AmbientNoise CenterFrequency FrequencyResolved; do
       inet -u Cmdenv -c "$config" -r 0 || exit 1
   done

Results
-------

.. figure:: media/mean-snir.svg
   :align: center
   :width: 100%
   :alt: Mean SNIR rises in both the noise and attenuation comparisons.

   Compare the two 12 kHz noise settings above the line and the two
   45 kHz attenuation calculations below it. Each bar represents one packet.

The spectrum change raised the measured signal-to-noise-and-interference
ratio from 33.36 dB to 38.74 dB in the noise pair. Resolving attenuation
across the band raised it from −8.34 dB to −5.20 dB in the attenuation pair.
The low receiver threshold lets all four packets arrive. The numerical
comparison illustrates the model's noise and attenuation calculations.

The README documents the source powers and reference units.
:download:`README <../README.md>`
