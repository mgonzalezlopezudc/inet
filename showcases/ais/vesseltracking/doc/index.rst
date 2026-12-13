AIS Vessel Tracking and Maritime Coverage
=========================================

If a vessel stops transmitting, how long can a shore station still
predict its position? In ``TrackingOutage`` the ship goes offline at
150 s and restarts at 240 s. The tracker has its own clock. It measures
age from the last received report.

.. figure:: figures/outage.svg
   :width: 100%
   :alt: Position predictions disappear at 162 seconds. The last reported position expires at 167 seconds. Both return at 301 seconds.

   Each colored interval in the lower rows represents available
   one-second samples. The ship is back online for 61 s before the
   first sample with a new position at 301 s.

The first stale sample occurs at 157 s, after 15 s without an update.
The tracker predicts motion for up to 20 s and expires the last position
after 25 s. Between 162 and 167 s a display could still show the last
reported location, but it would have no current prediction.

When does prediction help?
--------------------------

A last-position display holds the last reported point fixed. Dead
reckoning starts at that same point and advances along the reported
velocity for the age of the report. At 5 m/s a ship travels 100 m
in 20 s. On a straight leg at constant speed an accurate velocity
can remove nearly all of that lag.

Now suppose the vessel turns through 90° immediately after the report
and keeps the same speed. After 20 s the prediction is 100 m along
the old course and the ship is 100 m along the new one. The error
is the diagonal, about 141 m. Holding the last point would have
missed by only 100 m. A predictor can therefore become less useful
as its input ages.

An age limit bounds the time for which this assumption is trusted.
Shortening it removes older predictions from the error sample. A
lower mean error can then come at the cost of more blank time on the
display. Count the seconds of available output before comparing errors.

Four clocks behind one symbol
-----------------------------

A moving icon in Qtenv, a timestamped position report, a track at
shore and a sampled metric can all describe the same ship at slightly
different times. The independent navigation trace is the reference
for the ship's actual position. The radio supplies intermittent
updates. The tracker applies its age rules to the latest usable
report. Finally the observer asks the tracker for a sample once
per second.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 24-33

The limits have different purposes. A stale warning can flag an
old report while allowing a prediction. Reaching the prediction
horizon stops extrapolation. Expiry removes the retained position
as well. The setting that controls one transition cannot be used
to infer the other two. With one-second sampling, a displayed
transition is the first sample satisfying the new condition. The
underlying radio event can occur between samples.

Use the three transitions as a consistency check. Subtract the
configured 15, 20 and 25 s limits from 157, 162 and 167 s. All
three calculations point to a last update near 142 s. The vessel
goes offline at 150 s, when its shore record is already about
eight seconds old. Starting the age clock at shutdown would shift
all three predictions.

How to compare the tracks
-------------------------

In ``ReliableTracking`` the vessel follows the linear input trace.
``TrackingOutage`` reuses the same trajectory and changes node
availability. ``ManeuveringVessel`` changes the reference motion.
Pair each recording with its own truth file. A mismatch between
those files can produce a large apparent tracking error even
when every received position was decoded correctly.

The sampled position error is the distance from the reported or
predicted point to the reference position at *sample time*. The
coverage denominator includes every eligible sampling instant,
including those at which the receiver has no point to compare.
In the outage run only 160 of 300 samples have predictions,
about 53%. Its small conditional error says little about what a
display could show during the other 140 seconds.

The coverage experiments at the end change the radio path itself.
They let you ask whether a similar gap could arise with a transmitter
that remains operational throughout the run.

Measure availability before accuracy
-------------------------------------

Enable ``AisShowcases`` and run from ``showcases/ais/vesseltracking``.
The analyzer compares the shore samples with the independent navigation
track after a 60 s warm-up. It uses only available positions for each
error calculation.

.. code-block:: sh

   runs=$(mktemp -d)
   for c in ReliableTracking TrackingOutage ManeuveringVessel; do
       inet --release -u Cmdenv -c "$c" -r 0 --result-dir="$runs" || exit 1
       track=linear.csv
       if [ "$c" = ManeuveringVessel ]; then track=maneuver.csv; fi
       python3 analyze-tracking.py "$runs/$c-0.csv" "$track"
   done

.. list-table:: Run 0, seed set 0, 300 samples per case
   :header-rows: 1

   * - Case
     - Positions
     - Predictions
     - Mean prediction error
   * - ``ReliableTracking``
     - 299
     - 299
     - 0.193 m
   * - ``TrackingOutage``
     - 165
     - 160
     - 0.195 m
   * - ``ManeuveringVessel``
     - 299
     - 299
     - 0.226 m

The first two runs have nearly identical mean prediction errors.
Looking at that mean alone hides the 139 predictions lost during the
outage run. For delivery, airtime and information age, see
:doc:`../../trafficdensity/doc/index`.

Explore radio coverage
----------------------

The coverage configurations compare flat local coordinates at 1, 5, 20
and 40 km and WGS84 ECEF coordinates at the same mean-radius distances.
AntennaHeightCoverage compares shore antennas at 10, 30 and 50 m on a 20 km
link. The navigation reference stays at sea level. GmskCoverage exercises
the calibrated reception model on a 5 km lossy flat-sea link.

FleetCoverageFreeSpace and FleetCoverageMaritime use the shipped
fleet-tracks.ini, the same seed, power, station profiles and receiver
settings. The navigation and antenna providers share timestamped horizontal
waypoints and use their respective altitudes. Generate-fleet-tracks.py
reproduces the input and can also export ground-truth navigation CSV files.
The maritime case uses horizontal polarization to keep the initial short
intra-cluster links in the supported P.526 admittance domain.

The CSV stores raw simulation ticks, physical frequency in Hz, and desired
signal power in W. Delivery coordinates and motion retain the AIS integer
encodings. Tracker coordinates are degrees. Missing values are empty fields.
A completed run has a trailing COMPLETE record.

Download the simulation configuration.
:download:`omnetpp.ini <../omnetpp.ini>`
