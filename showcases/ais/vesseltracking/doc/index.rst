AIS Vessel Tracking and Maritime Coverage
=========================================

When a vessel goes radio-silent, how long can a shore tracker still estimate
where it is—and when does that estimate stop being trustworthy? In
``TrackingOutage``, a ship shuts down at 150 s and restarts at 240 s, while
the shore tracker runs its own age clock measured strictly from the last
decoded position report.

.. figure:: figures/outage.svg
   :width: 100%
   :alt: Position predictions disappear at 162 seconds. The last reported position expires at 167 seconds. Both return at 301 seconds.

   Colored intervals mark one-second samples where each tracker output is
   available. Even after the vessel restarts at 240 s, it remains in its
   initial listening period for 61 s before the first new sample appears at
   301 s.

In this run, the track turns stale at 157 s (15 s without an update),
dead-reckoning prediction stops at 162 s (20 s horizon), and the last reported
position expires at 167 s (25 s limit). Between 162 s and 167 s, a display can
still pin the last known fix, even though it no longer projects the vessel
forward.

.. video:: vesseltracking-packets.mp4
   :width: 100%
   :align: center

   ``TrackingOutage``, run 0. The last burst before the outage leaves at
   141.387 s. The first new burst leaves at 300.08 s, well after the radio
   returns at 240 s.

When does prediction help?
--------------------------

A static last-position display freezes a ship at its last decoded fix
:math:`\mathbf{p}_0` received at time :math:`t_0`. Constant-velocity dead
reckoning advances that fix forward along the reported velocity
:math:`\mathbf{v}_0` for the report's age :math:`\Delta t = t - t_0`:

.. math::

   \hat{\mathbf{p}}(t) = \mathbf{p}_0 + \mathbf{v}_0 (t - t_0).

At :math:`v = 5\;\text{m/s}`, a ship covers :math:`100\;\text{m}` in
:math:`20\;\text{s}`—so on a steady straight leg, dead reckoning removes
nearly all of the reporting lag.

Now suppose the vessel executes a 90° turn immediately after transmitting its
report while maintaining the same speed. After :math:`\Delta t = 20\;\text{s}`,
the extrapolated point lies :math:`v\Delta t = 100\;\text{m}` along the old
heading while the real vessel lies :math:`100\;\text{m}` along the new one,
yielding a Euclidean error of

.. math::

   e_{\text{DR}} = \sqrt{(v\Delta t)^2 + (v\Delta t)^2} = \sqrt{2}\,v\Delta t \approx 141\;\text{m}.

Simply holding the last reported position would have missed by only
:math:`100\;\text{m}`. Extrapolation therefore degrades as a report ages
whenever maneuvers are possible.

An age limit caps how long the constant-velocity assumption is trusted.
Tightening that horizon trims older, noisier estimates out of the error
distribution—lowering mean error only by creating more blank intervals on the
display. Always check how many seconds of output were actually available
before comparing accuracy numbers.

Four clocks behind one symbol
-----------------------------

A moving icon in Qtenv, a timestamped AIS report, a shore track record, and a
periodic evaluation sample can all describe the same vessel at slightly
different instants. The independent navigation trace provides ground truth;
the radio delivers intermittent reports; the tracker applies its three age
rules to the latest decoded fix; and the observer polls the tracker once per
second.

.. literalinclude:: ../omnetpp.ini
   :language: ini
   :lines: 24-33

Each configured limit serves a separate role—flagging a track as stale,
halting extrapolation at the prediction horizon, and expiring the retained
fix—so no single threshold can be inferred from the others. Because the
observer samples once per second, each transition appears at the first integer
second that satisfies the rule, even when the underlying radio event occurred
between ticks.

Use the three transitions as an arithmetic sanity check: subtracting the
configured 15, 20, and 25 s limits from 157, 162, and 167 s consistently
points to a last decoded update near 142 s. When the ship went offline at
150 s, its shore record was already about eight seconds old—starting the age
clock at shutdown instead of the last reception would mispredict every
transition by that offset.

How to compare the tracks
-------------------------

``ReliableTracking`` follows the linear input trace without interruption,
``TrackingOutage`` reuses the same trajectory while toggling node
availability, and ``ManeuveringVessel`` switches to a maneuvering reference
path. Always pair each simulation CSV with its matching ground-truth file, as
a mismatch produces large apparent errors even when every report is decoded
flawlessly.

At every eligible sampling instant, position error is the distance between the
reported (or predicted) fix and ground truth at *sample time*, while coverage
divides the number of available fixes by *all* eligible instants—including
blank ones. In ``TrackingOutage``, only 160 of 300 samples carry a prediction
(about 53%), so its small conditional error says nothing about the 140 seconds
during which the display had no prediction at all.

The radio-coverage configurations at the end of the suite replace node
shutdowns with realistic propagation loss, letting you test whether weak links
produce similar tracking gaps even when a ship's transponder stays online
continuously.

Measure availability before accuracy
------------------------------------

Enable the ``AisShowcases`` feature and run the three tracking cases from
``showcases/ais/vesseltracking``. After a 60 s warm-up, ``analyze-tracking.py``
evaluates shore samples against the matching ground-truth CSV, computing error
metrics strictly over available samples:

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

``ReliableTracking`` and ``TrackingOutage`` report virtually identical mean
prediction errors (0.193 m vs. 0.195 m), yet that average alone hides the 139
predictions lost during the outage. For how channel load drives packet
delivery, airtime, and information age at scale, see
:doc:`../../trafficdensity/doc/index`.

Explore radio coverage
----------------------

Additional configurations in ``omnetpp.ini`` isolate link-budget and earth
geometry effects:

* **Flat vs. spherical geometry** compares flat local coordinates at 1, 5, 20,
  and 40 km against WGS84 ECEF coordinates at the same mean-radius distances.
* **``AntennaHeightCoverage``** varies shore antenna height across 10, 30, and
  50 m on a 20 km link while keeping the navigation reference at sea level.
* **``GmskCoverage``** exercises the calibrated packet-level GMSK receiver on
  a 5 km lossy flat-sea link.
* **``FleetCoverageFreeSpace`` and ``FleetCoverageMaritime``** share
  ``fleet-tracks.ini`` along with identical seed, transmit power, station
  profiles, and receiver settings. Navigation and antenna providers share
  timestamped horizontal waypoints at their respective altitudes
  (``Generate-fleet-tracks.py`` reproduces the input and can export
  ground-truth navigation CSV files). The maritime variant uses horizontal
  polarization so that short initial intra-cluster links stay within the
  supported P.526 admittance domain.

Each output CSV stores raw simulation ticks, physical carrier frequency in Hz,
and desired signal power in W; delivery coordinates and motion retain native
AIS integer encodings, tracker coordinates are in degrees, missing entries are
left empty, and completed runs end with a trailing ``COMPLETE`` record.

Download the simulation configuration:
:download:`omnetpp.ini <../omnetpp.ini>`
