Analytical Acoustic Links
=========================

A direct-path dimensional medium sends one packet per run. One pair of
configurations changes the background noise spectrum. The other compares
attenuation at the center frequency with attenuation resolved across a
4.16 kHz band on a 10 km link.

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
