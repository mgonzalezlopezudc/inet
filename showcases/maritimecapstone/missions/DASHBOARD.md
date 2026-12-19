# Ocean mission dashboard

Open [compare.html](compare.html) for the eight ready-to-use pairs.
**Next AUV send** moves to the next vehicle transmission in run A and selects
0.01× playback. Press **Play** to follow the acoustic wave. **Next observation
event** steps through distinct event times in either selected run. The two
Reef configurations display the maximum temperature received so far.

To start with an empty [dashboard](dashboard.html), use **Open run JSON** or
drop a file onto the page. A file contains a JSON array of observatory runs.
Select two runs and use the shared clock to compare the number of unique shore
receipts. The first divergence compares ordered observation events by source,
sequence, event name and time. The comparison does not locate differences in
unrecorded internal events.

The page can run offline. Its `demo` JSON script element initially contains
`null`. The report generator may replace that text with an array of runs to
open with a ready-made example. An external file can still be selected.

To try the existing reference runs without the report generator, run from
`showcases/maritimecapstone` after loading the INET and OMNeT++ environments.

```sh
out=$(mktemp -d)
python3 observatory.py --run "$out/runs"
python3 -c 'import json,sys,pathlib; p=pathlib.Path(sys.argv[1]); print(json.dumps([json.loads((p/(s+".json")).read_text()) for s in ("Waves","WaveFallback")]))' "$out/runs" > "$out/compare.json"
```

Open `compare.json` in the dashboard. At 240 s the two runs show five and six
shore receipts respectively. Select an observation to inspect the recorded
sequence. The SVG scene supports pointer dragging and rotation. It displays the
latest supplied positions. The seabed, surface and rays are schematic, and the
scene does not compute propagation. Sensor, AUV and gateway battery curves
come from recorded samples. Their vertical scale adapts to the displayed range.

Optional `environment` entries are objects with `time`, `noiseDbm`,
`extinctionPerM`, `soundSpeed`, `heaveM`, `pitchDeg`, `depthM`,
`rxDbm` and `marginDb`. The last sample at or before the selected time is
displayed. These are analytical inputs or results supplied by the generating
experiment. The dashboard does not infer a radio reception from them.

The acoustic panel is specific to AUV source 202 and its buoy gateway. It
estimates one-way propagation delay as the straight-line separation divided
by the supplied sound speed. The estimated arrival of the latest AUV send
uses the recorded send time and positions sampled at that time. The ring
appears only during that estimated interval. A recorded buoy acceptance can
occur later because the estimate excludes packet transmission and protocol
processing. With no environment sound speed or positions, the estimate stays
blank.

For example, the saved Storm Fixed run sends an AUV observation at 66 s.
Its sampled separation is 17.73 m and its sound speed is 1,500 m/s. The
dashboard estimates wave arrival at 66.0118 s. The recorded buoy acceptance
occurs at 66.1894 s. The difference covers effects outside the straight-path
propagation calculation, including transmission and processing.

The environment panel labels the optical extinction separately. Acoustic
received power and margin refer to AUV-to-buoy transmission. Their difference
is the effective receive threshold from the generating analysis, which
combines its sensitivity and noise requirements. The dashboard cannot
separate spreading, absorption and Doppler losses from these snapshots.

The scenario designer displays a plan of the horizontal scene. Drag the three
nodes or edit their east and north coordinates. Download both files into this
`missions` directory. They define a NED network extending the existing
observatory and an INI configuration with the chosen local coordinates,
contact, waves and vehicle speed. Start the generated scenario from this
directory with `inet --release -u Cmdenv -f ocean.ini -c CustomOcean -r 0`.
Then run `python3 analyze_design.py results --output /tmp/designed-run.json`
and open that file in the dashboard. The analyzer accepts the exact generated
network and configuration names and checks the scalar and vector run IDs,
record identities and independent receipt measurements. The current replay
is unaffected.

The optional geographic panel converts local east and north offsets into
latitude and longitude relative to the entered WGS84 origin using local
meridional and transverse radii of curvature. It is intended for small scenes
away from the poles. This visualization does not change the simulation's
satellite or vessel positions and does not establish a geographic coordinate
system for its local acoustic or optical nodes.
