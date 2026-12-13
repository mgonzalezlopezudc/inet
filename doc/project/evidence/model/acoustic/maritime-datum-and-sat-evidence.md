# Bathymetric datum and satellite contact evidence

> **Kind:** report · **Status:** current · **Seal:** none · **Owns:** — · **Stands on:** [External evidence screening](maritime-external-evidence-screening.md)

## U5 GEBCO crop and chart datum

The official CEDA OPeNDAP endpoint reproduced all 144 elevation values
and pixel centres in the [pinned 2025 GeoTIFF crop](../../../../../examples/underwatermobility/data/geographic/README.md).
The corresponding 2025 type identifier is 17 throughout the crop,
which denotes a combination of direct measurement methods. The same
144 centres in the 2019 source identifier grid carry code 18, a
pre-generated grid made from mixed inputs. The 2019 documentation lists
EMODnet 2018 as a contributor. Code 18 supplies a source category and
the contributor list has no cell-level assignments. Neither gives the
survey provenance or vertical reference of the 2025 crop.
[GEBCO 2019 documentation, §§4.1 and 11](https://dap.ceda.ac.uk/bodc/gebco/global/gebco_2019/source_identifier_grid/GEBCO_2019.htm) ·
[GEBCO 2025 type and datum definitions](https://www.gebco.net/data-products-gridded-bathymetry-data/gebco2025-grid#gebco-2025-type-identifier-tid-grid).

At those centres, 2025 elevation minus 2019 elevation ranges from
−3.150 m to +0.200 m with a mean of −0.745 m. Only 48 of the 144
2025 elevations match the corresponding 2019 value rounded to the
nearest metre, with ties to even. This comparison checks the raster
registration and rules out a spatially constant change between the
published values. It cannot separate construction of the two grids
from their vertical references.

The Portuguese Instituto Hidrográfico coastal-contour WFS filter returned
five features from chart `24202_3ed`. Clipping the actual geometries to
the crop leaves the 20 m and 30 m depth contours. The other three features'
bounding boxes reach the search area, but their geometries lie outside it.
The WFS metadata places the depths on Portuguese Hydrographic Zero, 2.00 m
below the adopted Cascais 1938 level for this region. The Peniche tide
table independently gives the same offset and lists local benchmark ties.
This yields elevations of −22 m and −32 m relative to Cascais 1938 for
the two chart contours. The contours come from a 1:150,000 chart.
They provide a separately referenced comparison layer, with chart
generalization and lineage distinct from a surveyed tie for the GEBCO
pixels. Converting the GEBCO crop still needs the gridding inputs, their
documented vertical transformation and an uncertainty budget.
[Instituto Hidrográfico WFS metadata](https://metadata.hidrografico.pt/geonetwork/srv/api/records/7a0ddf2f-6b03-42c9-9a20-51a667e2d98a) ·
[Peniche tide table, printed p. 2–42](https://www.amn.pt/DGAM/Capitanias/Peniche/Lists/Documentos_AMN/Tabela%20de%20Mar%C3%A9s_2026_Peniche.pdf#page=2) ·
[Cascais 1938 reference](https://www.dgterritorio.gov.pt/atividades/geodesia/sistemas-referencia).

### Bathymetry reproduction

The following queries return the bounded archive subsets and the chart
candidate features. The four archive responses share the same 12
latitude and 12 longitude centres. Reverse the archive latitude order
before comparing elevations to row order in the GeoTIFF.

```sh
archive=https://dap.ceda.ac.uk/thredds/dodsC/bodc/gebco/global
slice='[31194:1:31205][41034:1:41045]'
subset() {
    curl --fail --silent --show-error --get "$archive/$1.ascii" \
        --data-urlencode "$2$slice" --output "$3"
}
subset gebco_2019/source_identifier_grid/GEBCO_2019_SID.nc sid sid2019.txt
subset gebco_2019/ice_surface_elevation/netcdf/GEBCO_2019.nc elevation elev2019.txt
subset gebco_2025/type_identifier_grid/netcdf/gebco_2025_tid.nc tid tid2025.txt
subset gebco_2025/ice_surface_elevation/netcdf/GEBCO_2025.nc elevation elev2025.txt
curl --fail --silent --show-error --get \
    https://webgeo4.hidrografico.pt/geoserver/hydrography/depcnt_coast/ows \
    --data service=WFS --data version=2.0.0 --data request=GetFeature \
    --data typeNames=hydrography:depcnt_coast --data outputFormat=application/json \
    --data 'bbox=-9.025,39.975,-8.975,40.025,urn:ogc:def:crs:OGC::CRS84' \
    --data 'srsName=urn:ogc:def:crs:OGC::CRS84' --output contours.json
```

In the OPeNDAP responses, the indexed lines after the variable's
`[12][12]` marker hold the raster values. Rasterio 1.5.0 read the
pinned GeoTIFF for the comparison. With Shapely 2.1.2, intersect each
GeoJSON geometry with `box(-9.025, 39.975, -8.975, 40.025)` and
discard empty intersections. The two retained feature IDs are
`depcnt_coast.1286` and `depcnt_coast.1287`.

## U16 reconstruction of the NorSat-2 uplink contact

Report ITU-R M.2435-0 Table 86 dates its initial uplink result
3 May 2018 at 06:13 UTC and gives a 150 s analysis period and
17 correctly received packets. The reconstruction uses the published
minute as the nominal start. The report names both a vessel terminal
and a fixed transmitter in Vardø, gives a nominal 12 s reporting
period, and provides no paired log of offers and outcomes. A single
periodic source with 12 s spacing could account for at most 13 nominal
offers in 150 s. Dividing the 17 reported successes by a
single-source nominal offer count therefore yields no valid success
rate. The data also give no application delivery times.
[ITU-R report, §§8.2.2–8.2.3 and Table 86](https://www.itu.int/dms_pub/itu-r/opb/rep/R-REP-M.2435-2018-PDF-E.pdf#page=115).

IAU CPS SatChecker returned four historical Space-Track TLEs for
NorSat-2 (NORAD 42828) on 2 and 3 May 2018. Skyfield 1.54 and SGP4
2.27 propagated the latest TLE at or before 06:13 UTC, with epoch
2018-05-02T16:56:59Z rounded to a second. The observer uses the
report's rounded fixed-site point (71° N, 31° E), a zero WGS84
ellipsoidal height, and an unobstructed, unrefracted geometric horizon.
This is a fixed-site cross-check. The report supplies no vessel track
suitable for replaying the analyzed interval.
[IAU CPS orbital-data API](https://satchecker.readthedocs.io/en/latest/tools_data_access.html) ·
[CEOS mission and catalogue ID](https://database.eohandbook.com/database/missionsummary.aspx?missionID=785).

| UTC or mask | Calculated result |
|---|---|
| 06:13:00 | Elevation 19.79°, slant range 1,418.14 km, straight-path light time 4.73 ms |
| 06:15:30 | Elevation 4.82°, slant range 2,371.87 km, straight-path light time 7.91 ms |
| 0° mask | Samples above or at the mask from 06:04:18 to 06:16:42 inclusive |
| 10° mask | Samples above or at the mask from 06:06:31 to 06:14:26 inclusive |
| 20° mask | Samples above or at the mask from 06:07:59 to 06:12:58 inclusive |

The next TLE gives the same 0° and 20° sample intervals and moves the
last 10° sample by one second. The estimated sub-satellite point at the
nominal start is 81.26° N, 13.35° E, about 88 km from the report's
81.6° N, 8.6° E entry. The 88 km difference compares the rounded
published reference with an orbit propagation at the nominal start.
The exact timestamp of the reference point and independent orbit truth
were unavailable. All 150 s are geometrically visible for the fixed
point at the 0° mask. The 10° case demonstrates how an assumed
threshold can exclude part of the same interval.

The modern ITU recommendation identifies what an allocated-session
trace must capture. The ship requests an uplink session, and the
satellite's allocation identifies the ship, logical channel, link ID
and session for the current sub-frame. An uplink acknowledgment can
extend use of the logical channel to subsequent sub-frames. The
channel mapping, request, allocation, and acknowledgment timestamps
are therefore separate from orbital visibility, spectrum
authorizations and ground delivery. That rule describes the 2026
edition. The 2018 demonstration reported early experimental waveform
reception and does not establish conformance to it.
[ITU-R M.2092-2 Annex 5, §§A5-3.2 and A5-3.10.5–6, A5-3.10.11](https://www.itu.int/epublications/ru/publication/recommendation-itu-r-m-2092-2-02-2026-technical-characteristics-for-vhf-data-exchange-system-in-the-maritime-mobile-service).

The geometric reconstruction can provide an independent visibility
input for a future trace with observed allocations. This test reported
onboard I/Q capture, S-band file downlink and deferred ground
demodulation. It leaves service grants, flight processing time,
feeder delivery time and final application outcomes unobserved.
The related meeting contribution is restricted to ITU TIES users.
[ITU-R contribution 266 access record](https://www.itu.int/md/R15-WP5B.AR-C-0266/en) ·
[INET configured allocation profile](heterogeneous-gateway-design.md#u16-c5-allocated-satellite-observation).

### Satellite reproduction

```sh
curl --fail --silent --show-error --get \
    https://satchecker.cps.iau.org/tools/get-tle-data/ \
    --data id=42828 --data id_type=catalog \
    --data start_date_jd=2458240.5 --data end_date_jd=2458242.5 \
    --output sat-20180503.json
```

Use the latest TLE no later than the report time. This excerpt prints
the endpoints, the sub-satellite point and the first and last
one-second samples at each mask. The test used the Skyfield built-in
timescale and NumPy 2.5.5.

```python
import json
from pathlib import Path

import numpy as np
from skyfield.api import EarthSatellite, load, wgs84

records = json.loads(Path("sat-20180503.json").read_text())["data"]
timescale = load.timescale()
start = timescale.utc(2018, 5, 3, 6, 13)
satellites = [
    EarthSatellite(row["tle_line1"], row["tle_line2"], "NorSat-2", timescale)
    for row in records
]
satellite = max(
    (candidate for candidate in satellites if candidate.epoch.tt <= start.tt),
    key=lambda candidate: candidate.epoch.tt,
)
site = wgs84.latlon(71, 31, elevation_m=0)
path = satellite - site
endpoints = timescale.utc(2018, 5, 3, 6, 13, [0, 150])
elevation, _, distance = path.at(endpoints).altaz()
point = wgs84.subpoint(satellite.at(start))
print(satellite.epoch.utc_iso(), point.latitude.degrees, point.longitude.degrees)
print(elevation.degrees, distance.km, distance.km / 299.792458)
samples = timescale.utc(2018, 5, 3, 6, 0, np.arange(1800))
elevation, _, _ = path.at(samples).altaz()
for mask in (0, 10, 20):
    indices = np.flatnonzero(elevation.degrees >= mask)
    print(mask, samples[indices[0]].utc_iso(), samples[indices[-1]].utc_iso())
```
