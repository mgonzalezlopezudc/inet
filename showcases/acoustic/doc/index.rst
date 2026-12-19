Analytical Acoustic Links
=========================

Can two underwater links experience the exact same transmission loss at their
center frequency and still deliver noticeably different amounts of signal power?
Picture slicing a receiver's passband into narrow frequency strips: although the
acoustic wave in every strip travels the same distance through water, absorption
attenuates higher frequencies far more strongly than lower ones.

This showcase isolates those spectral effects by sending a single packet along a
direct underwater path. First, we swap the background noise model while holding
the signal fixed and observe how the receiver's signal-quality estimate responds.
Next, we hold the noise model fixed and compare two ways of evaluating
attenuation across a 4.16 kHz band over a 10 km link.

.. video:: acoustic-packets.mp4
   :width: 100%
   :align: center

   ``AmbientNoise``, run 0. Four frames leave 100 s apart. Compare the 1.1 s
   transmission with the 667 ms travel time. The recording extends the run to
   304 s.

Why Bandwidth Matters
---------------------

A hydrophone captures the desired signal together with ambient background noise
and any competing transmissions. Writing their in-band received powers in watts
as :math:`S`, :math:`N`, and :math:`I`, respectively, the
signal-to-noise-and-interference ratio (SNIR) is

.. math::

   \mathrm{SNIR} = \frac{S}{N + I}, \qquad
   \mathrm{SNIR}_{\mathrm{dB}} = 10 \log_{10}\!\left(\frac{S}{N + I}\right).

Powers must always be summed in linear units (watts) before converting the ratio
to decibels. Because only one transmitter is active in this experiment,
:math:`I = 0`.

Ambient ocean noise is specified as a power spectral density (PSD),
:math:`S_N(f)`, measured in watts per hertz. The total noise power admitted by a
receiver with passband :math:`[f_1, f_2]` is therefore the spectral integral

.. math::

   N = \int_{f_1}^{f_2} S_N(f)\,df.

For a flat (white) spectrum, doubling the passband width simply doubles
:math:`N`, which costs roughly 3 dB of SNIR if the signal already fits inside
the narrower band. Under a realistic, frequency-sloping Wenz ambient noise
spectrum—shaped by surface wind and shipping activity—each narrow frequency
strip contributes differently according to its local spectral density. A single
noise value quoted at one frequency therefore cannot describe every receiver.

The signal power undergoes an analogous spectral weighting. As sound propagates
over distance :math:`d`, geometric spreading distributes energy over an
expanding wavefront while frequency-dependent Thorp absorption :math:`\alpha(f)`
(in dB/km) removes energy exponentially with range. The resulting transmission
loss at frequency :math:`f` is

.. math::

   \mathrm{TL}(d, f) = k \cdot 10 \log_{10}(d) + \alpha(f)\,d,

where :math:`k` is the spreading factor. Over a 10 km path, even a modest
difference in :math:`\alpha(f)` across the passband compounds into a substantial
gap in linear power. Integrating the attenuated signal power across frequency
sub-bands,

.. math::

   S = \int_{f_1}^{f_2} S_{\mathrm{tx}}(f)\,10^{-\mathrm{TL}(d, f)/10}\,df,

preserves the stronger contribution from the lower-frequency edge of the band,
whereas collapsing the entire passband onto the center-frequency loss hides it.

**Before running**, predict which measurement will expose this difference if
both packets still clear the decoding threshold. In the attenuation pair below,
the two bars differ by 3.14 dB—a factor of about 2.06 in linear SNIR—yet a
packet-success counter would report the exact same result in both runs.

Building the Link Budget in INET
--------------------------------

Imagine selecting a hydrophone for a seabed instrument: one datasheet specifies
its operating passband, while a site survey characterizes the local ambient
noise spectrum. To determine whether telemetry reports will be decodable, we
need to know how much transmitted signal power survives inside *that same band*.
This showcase deliberately strips away channel access, retransmissions, and
queueing so that the physical-layer link budget stands alone.

Open ``AcousticComparison.ned`` to inspect the topology. An active packet source
feeds a transmitting ``GenericRadio``, while a second radio feeds a passive
sink. Two stationary mobility modules fix the antenna positions, and
``AcousticRadioMedium`` models the intervening water. The source emits a single
14-bit abstract packet—small enough to keep attention squarely on signal physics
rather than protocol framing.

Because INET's dimensional signal representation models power as a function of
both time and frequency, the receiver admits only the energy falling within its
listening band. To ensure a fair comparison, both radios share the same center
frequency and bandwidth. In the first pair of runs, the link operates at 12 kHz
with a 1 kHz bandwidth over a 1 km path, and only the background noise model
changes:

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 30-37

The fixed reference spreads a constant power spectral density across frequency,
whereas the ambient model computes a frequency-dependent spectrum from the
configured wind speed and shipping activity. Do not assume that *ambient*
automatically means noisier: a realistic spectrum can sit above a flat reference
in one frequency region and below it in another. Here the transmitted signal is
identical in both runs, so the 5.38 dB SNIR improvement reflects roughly 3.45
times less effective in-band noise power.

Testing the Loss Model Separately
---------------------------------

The second pair of configurations moves the receiver to 10 km and drives a 1 W
source across a 4.16 kHz band centered at 45 kHz (spanning 42.92 to 47.08 kHz).
Because absorption increases steeply with frequency in this range, the lower
edge of the passband experiences noticeably less attenuation than the upper edge
and therefore contributes disproportionately to the total received power.
Averaging the decibel losses first before converting to linear power would
underestimate that contribution.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 49-52

Enabling frequency-resolved attenuation instructs the medium to evaluate
transmission loss across ten frequency intervals rather than only at the center
frequency. When interpreting the results, compare mean SNIR *within* each pair:
comparing the first and last bars directly would conflate simultaneous changes
in range, transmit power, center frequency, bandwidth, and background noise.

If you open the simulation in Qtenv, expand both radios and trace the first
transmission. At the configured sound speed, the leading edges of transmission
and reception should be separated by about 0.67 s at 1 km and 6.67 s at 10 km.
Check the reception duration separately: increasing the propagation distance
shifts the packet in time without altering its on-air duration for a given
bitrate.

Running the Showcase
--------------------

Enable ``AcousticAnalyticalExamples`` and run the four configurations from
``showcases/acoustic``:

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

Switching from the flat reference to the ambient noise spectrum raises the
measured SNIR from 33.36 dB to 38.74 dB in the 12 kHz noise pair. Resolving
attenuation across ten frequency intervals raises the measured SNIR from
−8.34 dB to −5.20 dB in the 45 kHz attenuation pair. Because the receiver
threshold is set low, all four packets are decoded successfully, making the
scalar SNIR measurements a clean window into the noise and attenuation models.

The :download:`README <../README.md>` documents the source powers and reference
units.
