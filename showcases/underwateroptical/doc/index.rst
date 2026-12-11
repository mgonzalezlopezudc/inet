Optical and Acoustic Transfer on the Same Survey
================================================

A survey vehicle sends three 16-byte observations to a logger at 1, 4 and
7 s. Both runs follow the same track. Static routes select either the
optical or acoustic interface for every observation.

.. figure:: media/optical-alignment.svg
   :align: center
   :width: 100%
   :alt: The logger lies inside the optical beam at 1 and 7 s and outside it at 4 s.

   Top view of the 20° half-angle beam. The vehicle moves sideways
   without turning. At 4 s the dashed orange line points to the logger.

Running the Showcase
--------------------

Enable ``OpticalAcousticComparison`` and run from
``showcases/underwateroptical``.

.. code-block:: sh

   inet -u Cmdenv -c OpticalBearer -r 0
   inet -u Cmdenv -c AcousticBearer -r 0
   python3 analyze_survey.py --bearer optical 'results/OpticalBearer-#0.vec'
   python3 analyze_survey.py --bearer acoustic 'results/AcousticBearer-#0.vec'

Results
-------

.. list-table::
   :header-rows: 1

   * - Bearer
     - Records delivered
     - Survey goodput
     - Mean delay
   * - Optical
     - 2 of 3
     - 4 B/s
     - 0.632 ms
   * - Acoustic
     - 3 of 3
     - 6 B/s
     - 170.787 ms

At 4 s a 10 m lateral offset takes the logger outside the optical beam.
The acoustic link still delivers that observation. The analyzer checks
which MAC transmitted and measures goodput over the full 8 s survey.

The README explains how contact-window goodput is calculated.
:download:`README <../README.md>`
