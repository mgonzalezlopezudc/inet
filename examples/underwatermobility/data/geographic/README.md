# GEBCO 2025 geographic preparation fixture

Source: GEBCO Compilation Group (2025), GEBCO 2025 Grid,
[doi:10.5285/37c52e96-24ea-67ce-e063-7086abc05f29](https://doi.org/10.5285/37c52e96-24ea-67ce-e063-7086abc05f29).
GEBCO places the grid in the public domain and permits redistribution and
adaptation, subject to attribution and the other [terms of use](https://www.gebco.net/data-products/gridded-bathymetry/terms-of-use).
It is not suitable for navigation or safety at sea, and inclusion here does
not imply any endorsement by GEBCO or its partners.

The 12×12 `gebco2025-crop.tif` is an unmodified pixel window of the
[Australian Antarctic Division's cloud GeoTIFF copy](https://source.coop/ausantarctic/gebco),
read on 2026-12-11. Its outer bounds are west -9.025°, east -8.975°, south
39.975°, north 40.025°; its SHA-256 is recorded in `config.json`. It has
15-arcsecond source spacing and 1 m integer elevation values. To regenerate
the 5×5 local grid from the pinned crop, from the repository root:

```sh
python3 examples/mobility/maritime/scripts/convert_geographic_bathymetry.py \
  --source examples/underwatermobility/data/geographic/gebco2025-crop.tif \
  --config examples/underwatermobility/data/geographic/config.json \
  --output examples/underwatermobility/data/geographic/local
```

This optional conversion needs rasterio and pyproj. It samples nearest source
cells at local pixel centres using a WGS84 topocentric transform at the
declared ellipsoidal reference height. Local extent is [-750,750) m east and
south, with 300 m output spacing. At 40°N, source cells are approximately
356 m east-west by 463 m north-south; nearest sampling has an approximately
292 m maximum horizontal centre displacement. This resampling displacement is
distinct from unknown vertical value error and source-data accuracy.

The modeled flat surface is defined at zero of the source grid's own elevation
reference, and local depth is its difference from source elevation. GEBCO
generally assumes mean sea level, but warns of different source datums in some
shallow areas. The actual datum consistency at this crop, its relationship to
local physical sea level, tides and depth uncertainty have not been verified.
The WGS84 reference ellipsoid height is used only for horizontal projection;
no geoid height or measured surface height is inferred from it. This fixture
validates conversion under the explicit source-zero model, not an absolute
vertical-datum or surveyed-seabed accuracy claim.
