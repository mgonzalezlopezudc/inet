Imported Acoustic Channel Snapshots
===================================

A stationary sensor sends three packets to a buoy 150 m above it. The
analytical control uses direct-path propagation and attenuation. The
imported control uses synthetic delay and power-gain snapshots for the
same geometry.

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
