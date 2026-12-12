Acoustic ALOHA and Slotted FAMA
===============================

Two stationary sensors send UDP observations to a common sink under
ALOHA and Slotted FAMA. The experiment pairs two source intervals and
two ranges across three relative source phases.

Running the Showcase
--------------------

Enable ``AcousticReservationMacShowcases`` and run from
``showcases/acousticfama``.

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in Aloha Fama; do
       inet --debug -u Cmdenv -c "$config" -r 0..11 --result-dir="$result_dir" || exit 1
   done
   python3 summarize.py "$result_dir"

Results
-------

.. figure:: media/fama-delay.svg
   :align: center
   :width: 100%
   :alt: Slotted FAMA increases delivery and delay for each range and interval.

   Each row pairs the same three source phases. Delivery includes all
   runs. Mean delay excludes the ALOHA run with no deliveries in each pair.

At 150 m with 2 s between offers, delivery averaged 37% for ALOHA and
85% for Slotted FAMA. Mean delay among runs with deliveries was 0.893 s
and 72.054 s respectively. FAMA trades extra reservation traffic and
waiting time for higher delivery in this synthetic workload. The
observation horizon includes the queue-draining period.

Short-Range Tone Access
-----------------------

The short-range configurations compare ALOHA, Slotted FAMA and
synchronized binary tone access at 38 m and 75 m sensor-to-sink range.
Enable ``AcousticToneMac`` for the third profile. All three profiles
share the 25 kHz data band. The tone MAC uses a separate 11.52 kHz
contention band and includes the tone radios in its electrical energy
total.

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in AlohaShortRange FamaShortRange ToneShortRange; do
       inet -u Cmdenv -f tonecomparison.ini -c "$config" -r 0..11 --result-dir="$result_dir" || exit 1
   done
   python3 summarize.py --short-range "$result_dir"

At 75 m with 2 s between offers, the three paired runs averaged 97%
delivery for binary tone access and 85% for Slotted FAMA. At an 8 s
interval both delivered all offers, and the tone profile consumed
91.64 J compared with 83.48 J for Slotted FAMA. These values depend
on the configured electrical profiles and ideal synchronized clock.

The README reports all paired measurements.
:download:`README <../README.md>`
