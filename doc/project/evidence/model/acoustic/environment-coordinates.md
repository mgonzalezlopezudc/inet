# Underwater scene coordinates

> **Kind:** decision · **Status:** current · **Seal:** none · **Owns:** local underwater frame convention · **Stands on:** [U5 environment plan](../../../../../plan/pending/u5-environment.md)

Synthetic scenes use a local Cartesian frame in metres. The x axis points east, y points south and z points up. The horizontal water surface is at `surfaceZ`, default 0 m. A depth d is nonnegative and maps to `z=surfaceZ-d`. A 150 m deep sensor at the origin therefore has position `(0,0,-150)` m when `surfaceZ=0`.

Geographic preparation uses `Wgs84AnchoredGeographicCoordinateSystem` with heading 90 degrees, zero elevation and bank. Its input anchor includes latitude, longitude and ellipsoidal altitude. Horizontal track and raster points are projected at that reference ellipsoidal altitude. Their simulation z is assigned from modeled water surface and normalized depth, independently of the projected ellipsoid height. The adopted local surface plane is an explicit approximation.

The handoff metadata contains `frameId`, axis order and units, `surfaceZ`, and `extentM` with minimum and maximum x and y. A geographic frame additionally contains anchor latitude and longitude, ellipsoidal altitude, source vertical datum, the explicit source-to-surface conversion, transform implementation and version, and estimated horizontal and vertical errors. Reject a real dataset when its vertical datum cannot be reconciled with the selected surface. Synthetic frames declare their origin and omit a geographic anchor. A coordinate identifier alone does not establish a vertical datum.

Track input has the header `time_s,x_m,y_m,depth_m`. Rows contain finite coordinates and nonnegative depth at strictly increasing times. Quantize times using `simulationTimeScaleExponent` with nearest-tick ties to even, reject collapsed rows, and write exact decimal seconds. A separate launcher preflight must check the actual runtime resolution and the BonnMotion decimal-to-double-to-SimTime conversion. The [playback probe](bonnmotion-playback-design.md) records why the converter and playback cannot rely on the current reader without those checks.

## Independent coordinate controls

The debug probe at `/tmp/inet-u5-probe/` instantiated the production WGS84 anchored coordinate module at latitude 40 degrees, longitude −8 degrees and ellipsoidal altitude 20 m. It compared its scene coordinates with the PROJ 9.7.1 `cct` geodetic-to-ECEF-to-topocentric pipeline. The comparison negated PROJ's north coordinate to obtain scene south. It checked the anchor, independent 0.001-degree east and south offsets, and two diagonal points at ±0.01 degrees. The largest three-dimensional difference was 5.1e-12 m. The production inverse returned latitude and longitude within 1e-10 degrees and altitude within 1e-7 m.

The east control mapped to `(85.394124354,-0.000479008,-0.000570859)` m. The south control mapped to `(0,111.034972028,-0.000968963)` m. The diagonal controls reached approximately 1.4 km from the anchor. At their common 20 m ellipsoidal altitude, they lay about 0.154 m below the horizontal tangent plane. A conservative spherical estimate with a 6300 km minimum radius bounds this separation by approximately 0.32 m for distances up to 2 km. This estimate describes the flat-plane approximation for the tested local region. Source grid resolution, actual water-surface height and vertical datum uncertainty are separate inputs.

The independent Python fixture [test_underwater_coordinates.py](../../../../../examples/mobility/maritime/scripts/test_underwater_coordinates.py) checks axis direction and depth sign and compares five controls with the PROJ pipeline when `cct` is available. The production probe and fixture both passed. The Python check uses a separate WGS84 ECEF and local-frame calculation.

## Cartesian chart binding

A `cImageFigure` on the network canvas used an upper-left anchor at `(-500,-500)` and size `1000×1000`. The unprojected `CanvasProjection` mapped the three scene controls to the same canvas x and y values. Thus, for a 1000 by 1000 pixel image whose outer rectangle spans x and y in `[-500,500]` m, continuous image coordinates are `u=x+500`, `v=y+500`. Pixel centres are half a pixel inside their cells. Positive x moves right and positive y moves down. The probe checked the figure bounds and production projection numerically in Cmdenv, with no ECEF map projection installed.

`GeoMapCanvasVisualizer` installs an equirectangular ECEF map projection and is unsuitable for these raw local coordinates. The existing GNSS model reads geographic tracks and uses great-circle interpolation. Its untimed track speed is based on horizontal distance and its velocity is estimated by a finite difference. The local underwater playback plan therefore uses separately prepared Cartesian traces.

The chart geometry and geographic controls are synthetic. They do not validate chart registration against an external raster or establish geoid, bathymetric or navigation accuracy.

## Normalized local bathymetry

The offline [grid preparation script](../../../../../examples/mobility/maritime/scripts/prepare_bathymetry.py) reads a JSON manifest and CSV rows in increasing scene y order. Columns increase in scene x. The manifest contains pixel-centre `originX` and `originY`, positive `dx` and `dy`, integer `nx` and `ny`, `frameId`, `surfaceZ`, `verticalDatum`, a `nodata` token, and a `source` object with dataset, version, license, SHA-256 and preprocessing fields. A CSV cell is `land`, the declared nodata token, or a finite positive water depth in metres. Lookup returns the cell category and depth with lower-inclusive, upper-exclusive bounds around each pixel centre.

The parser rejects mismatched dimensions, invalid water depths, nonfinite geometry and a frame mismatch. It validates all input before publishing the two normalized files. The [grid tests](../../../../../examples/mobility/maritime/scripts/test_prepare_bathymetry.py) cover non-square cells, east/south orientation, exact boundaries, land, nodata, outside positions and preservation of existing outputs after invalid input. The core script consumes an already reprojected local grid. The optional geographic preparation and its limited datum assumptions are recorded in [environment-results.md](environment-results.md).
