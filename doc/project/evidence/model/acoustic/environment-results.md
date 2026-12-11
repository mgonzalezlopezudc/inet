# Underwater environment implementation evidence

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [U5 underwater environment plan](../../../../../plan/pending/u5-environment.md)

The synthetic frame and numerical coordinate checks are described in
`environment-coordinates.md`; BonnMotion initialization and terminal checks
are in `bonnmotion-playback-design.md`. The reusable dataset lives in
`examples/underwatermobility/data` and its `manifest.json` identifies the
frame, cell registration, source, and SHA-256. It is an invented CC0 grid,
not geographic measurements. The path, vertical survey and prescribed drift
are prepared with one metre of clearance, including segment interiors. The
stationary sensor is 100 m deep in a 120 m cell. The depth chart is rendered
from the grid and the static orange polyline follows the Survey waypoints.

With OMNeT++ 6.5 debug and the matching integrated `libINET_dbg`, Cmdenv runs
of `showcases/underwatermobility/omnetpp.ini` completed: Survey and Vertical
at 21 s, and Drift at 51 s. The showcase is a mobility example, and does not
itself transmit packets. The separate `UnderwaterTrackPropagation_1.test`
exercises the acoustic medium with stationary and mobile prepared positions.
These smoke runs do not establish GUI/headless equivalence.

The underwater preparation, coordinate, constraint, drift and transect tests,
along with existing maritime AIS/map preparation tests, passed 46 Python
unit tests using pyais 3.3.1. No network access was used by these tests.
The cross-section tool uses supplied track points. An isolated Qtenv Survey
smoke showed the chart, path and three nodes, and reached the same 21 s and
event #3 as Cmdenv. The [charted gateway](gateway-results.md) exercises the
same survey track in a packet-producing topology. Its seed-0 Qtenv and
Cmdenv runs matched sampled coordinates, mobility signal counts, queue
measurements, and packet delivery times. The final configuration disables
both mobility-driven display-string updates and watched display text so
redraws do not sample the track.

## Mobility-only feature build

An isolated debug build on 2026-12-11 used `opp_featuretool disable -f all`,
then `opp_featuretool enable -r UnderwaterMobilityExamples` and
`make MODE=debug -j3`. The enabled feature list was exactly
`UnderwaterMobilityExamples`, `Mobility`, `Ipv4`, `Udp` and `Loopback`;
Acoustic, Janus and VDES were disabled. The resulting library passed all
three production-linked module fixtures: `BonnMotionInitialSegment_1.test`
(four scenarios), `BonnMotionFinalAttosecond_1.test`, and
`UnderwaterTrackMobility_1.test`. Native `opp_test` reported three passes,
zero failures, and `ldd` selected the isolated debug library.

Initially, feature-only discovery failed because disabled MobilityExamples and
MobilityShowcases excluded the parent packages of the underwater examples.
The examples and showcase now have independent top-level packages, registered
to UnderwaterMobilityExamples. With the generated exclusions unchanged and
the same feature-only library, Survey and Vertical finished at 21 s and Drift
at 51 s. Disabling UnderwaterMobilityExamples added both new packages to the
exclusions and the Survey network was no longer discoverable; the feature was
then restored. This is a package-discovery check, not a feature-off rebuild.
The isolated library SHA-256 was
`eca1dfd3420cbd08cb2e56e76958d57fc1ab8cea68f63ea6fd75adce264135cb`.
The scratch and logs are `/opt/workspace-opt/inet-u5-feature.IW3DDa` and
`/tmp/inet-u5-feature-*.log`.

The full project fingerprint/chart baselines remain integration checks. The
geographic fixture below does not establish real-world seabed or physical
vertical-datum accuracy.

## Geographic data feasibility probe

On 2026-12-11, rasterio 1.5.2 / GDAL 3.12.2 read the GEBCO_2025 cloud
GeoTIFF at `https://data.source.coop/ausantarctic/gebco/GEBCO_2025.tif`.
The file reported EPSG:4326, 0.0041666667° spacing, and nodata -32767.
The associated GIS environment also had pyproj 3.8.0 / PROJ 9.8.1. The
[GEBCO_2025 product](https://www.gebco.net/data-products-gridded-bathymetry-data/gebco2025-grid)
identifies DOI 10.5285/37c52e96-24ea-67ce-e063-7086abc05f29; the
[terms of use](https://www.gebco.net/data-products/gridded-bathymetry/terms-of-use)
permits copying and adaptation with attribution and other stated conditions.

The [pinned 12×12 crop and preparation details](../../../../../examples/underwatermobility/data/geographic/README.md)
record the distributor, bounds, SHA-256, datum assumption, and conversion
command. The offline converter produced a 5×5 local grid with 300 m spacing.
Nine independently calculated WGS84/ECEF controls, including centres near
all four boundaries, agreed with converted horizontal points to within
1.5e-9 m, below the required 30 m. Their normalized depths matched values
manually indexed from the source crop. The source grid spacing is about
356×463 m at this latitude; nearest-source-centre displacement is at most
about 292 m. Neither spacing nor displacement estimates actual bathymetry
error. The zero-datum model is explicit, but the physical source datum and
its uncertainty at the crop remain unverified; this evidence does not establish
an absolute local sea-surface height or a geoid conversion.
