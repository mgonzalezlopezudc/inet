Acoustic ALOHA and CSMA
=======================

Two collocated sensors send periodic UDP traffic to a receiver 150 m
away. Each ALOHA and CSMA pair uses the same geometry, noise, power,
offer interval, and initial source phases.

Running the Showcase
--------------------

Enable ``AcousticNetworkingShowcases`` and run from
``showcases/acousticnetwork``. The analyzer uses Matplotlib and SciPy.

.. code-block:: sh

   inet --debug -u Cmdenv -c Aloha -r 0..29
   inet --debug -u Cmdenv -c Csma -r 0..29
   python3 analyze.py results --output analysis

Results
-------

.. figure:: media/csma-delivery.svg
   :align: center
   :width: 100%
   :alt: CSMA delivers a larger share of packets at all three offer intervals.

   Means and 95% Student-t intervals across ten runs per setting.
   The two widest intervals extend below zero because the symmetric
   calculation does not constrain the bounds to the range of a ratio.

At the 5 s offer interval, the mean delivery ratio was 0.30 for ALOHA
and 1.00 for CSMA across ten runs per MAC. At 2 s it was approximately
0.004 and 0.682 respectively. The summary reports 95% Student-t
intervals across runs. Delay and energy per delivered byte are
undefined in runs without a delivery.

The README gives the complete results and the analysis method.
:download:`README <../README.md>`
