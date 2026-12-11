Mobile Acoustic Channel Replay
==============================

Two survey nodes travel along parallel tracks with 150 m separation.
Both configurations send three identical UDP observations. The imported
medium selects delay and gain using the declared tracks and departure
time. The analytical medium computes those values from the same
trajectory and direct-path model.

Running the Showcase
--------------------

Enable ``MobileAcousticReplayShowcase`` and run from
``showcases/acousticmobilereplay``.

.. code-block:: sh

   inet -u Cmdenv -c Imported -r 0
   inet -u Cmdenv -c Analytical -r 0
   python3 check_replay.py results

Results
-------

Each configuration delivered three observations with 100 ms propagation
delay. The imported gain of 0.00004 produced a linear SNIR of 40. The
analytical gain was approximately 0.000517 and yielded a linear SNIR of
517. The imported gain is a synthetic input.

The README explains how to regenerate and check the dataset.
:download:`README <../README.md>`
