Fixed-Endpoint Acoustic Channel at an Observation Gateway
=========================================================

Two stationary sensors and a buoy run the same traffic and receiver
settings with two media. The direct-path control computes loss and
delay. The imported channel uses a synthetic fixed-endpoint table.

.. figure:: media/fixed-links.svg
   :align: center
   :width: 100%
   :alt: The two imported sensor-to-buoy links have equal delay and gain.

   The imported table assigns each uplink the same propagation delay.
   The Ethernet segment is outside the acoustic channel model.

Running the Showcase
--------------------

Enable ``MaritimeImportedChannelShowcase`` and run from
``showcases/maritimegatewayimport``.

.. code-block:: sh

   result_dir=$(mktemp -d)
   for config in PairedDirect ImportedChannel; do
       inet --debug -u Cmdenv -c "$config" -r 0..4 --result-dir="$result_dir" || exit 1
   done
   python3 analyze_pair.py "$result_dir" --plot "$result_dir/comparison.png" > "$result_dir/metrics.csv"

Results
-------

Both cases deliver eight observations per run and have a mean
end-to-end delay of 0.971226 s. The prescribed imported delays match the
direct-path delays in this geometry. The gains differ, and both are
above the configured receiver threshold.

The README records the dataset provenance and validation.
:download:`README <../README.md>`
