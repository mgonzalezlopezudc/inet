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
