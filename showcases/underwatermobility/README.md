# Underwater mobility and bathymetry

This synthetic research example places a buoy at the surface and a fixed
sensor 100 m below it. Select `Survey`, `Vertical`, or `Drift` in
`omnetpp.ini`. The survey follows a prepared three-dimensional path; Vertical
moves between 20 m and 40 m depth at a fixed horizontal coordinate; Drift
applies a prescribed eastward current of 0.2 m/s for 50 s. The orange line on
the chart is the Survey path, and the static label describes that path only.
The nodes in this mobility showcase do not exchange acoustic packets; the
acoustic propagation module test exercises the same prepared mobility model.

The 300 m square grid uses the synthetic local frame `synthetic-east-south-up`:
x is east, y south, z up, and the surface is z=0. Depth is positive down.
Grid values are cell-centred and are research input, not measured seabed or
ground truth. Each prepared trajectory has been checked over every segment
against the grid with 1 m clearance, and the fixed sensor is at (250,250,-100)
in a 120 m deep cell. The grid and current are invented, have no geographic
datum, and are not for navigation or safety decisions. No continuous runtime
seabed enforcement, hydrodynamics, current-field realism, or seabed acoustic
reflection is implied. A real geographic grid needs a documented datum and
conversion to the same horizontal frame and local surface; an unresolved
vertical datum is not a valid zero-offset assumption.

See [example preparation](../../examples/underwatermobility/README.md)
for reproducible commands, inputs, and a depth cross-section. The chart and
path are static graphics; moving mobility getters are not bound to canvas
redraws. No OSG renderer is needed.

## Waypoint survey mission

Open `waypoint-mission.ini` for the mobility-only survey. The vehicle moves 20 m east at 2 m/s, dwells for 3 s, then moves 10 m south to its final position at 18 s. It stays there through the 26 s horizon. The depth is 10 m along the entire track.

The trace was generated from waypoints (50, 50), (70, 50) and (70, 60) in the example's local frame, with 1 m minimum bathymetry clearance. The same track generator can prepare other routes. [Survey generation instructions](../../examples/underwatermobility/README.md#generate-a-waypoint-survey)

## Live propulsion accounting

Enable `UnderwaterMissionPropulsionShowcase` for `livepropulsion.ini`.
Both runs approach the sampling waypoint in 10 s. `Timeout` waits the
full 3 s dwell, then takes a 5 s departure leg and parks at 18 s.
`EarlyCompletion` sends a local sample-completion event after 2 s of
sampling, takes the alternate 5 s leg, and parks at 17 s.

The mission phase drives a 4 W moving load and a 1 W sampling load.
The electrical storage reports 63 J used after timeout and 62 J after
early completion. Both totals hold through 26 s. The loads are synthetic.

![Recorded mission phases, power demand and cumulative energy for both runs](doc/live-propulsion.png)

Run both configurations and reproduce the figure with Matplotlib.

```sh
inet -u Cmdenv -f livepropulsion.ini -c Timeout -r 0
inet -u Cmdenv -f livepropulsion.ini -c EarlyCompletion -r 0
opp_scavetool x 'results/Timeout-#0.vec' 'results/EarlyCompletion-#0.vec' -F CSV-R -o /tmp/live-propulsion.csv
python3 plot_live_propulsion.py /tmp/live-propulsion.csv /tmp/live-propulsion.png
```
