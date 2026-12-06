# Convert SUMO building footprints

Three Python unit tests call the converter directly. The converter reads
selected SUMO polygon IDs and emits cuboid objects for INET's physical
environment. [test_buildings.py](test_buildings.py) · [Converter](../../../showcases/wireless/sumobuildings/convert-buildings.py)

| Input | Expected result |
| --- | --- |
| Select `warehouse` with height 12 m and material `concrete`. Also supply an unselected geographic polygon. | Exactly one object named `warehouse`. Its minimum corner is `(85, 65, 0)` m and its dimensions are `20 × 30 × 12` m. |
| Select an invalid footprint. The five subcases supply an explicitly geographic polygon, missing coordinate metadata, a skewed quadrilateral, crossed corner order, or a NaN coordinate. | Each raises a `ValueError` that identifies the offending footprint. An explicitly geographic polygon is rejected even when the caller declares unmarked coordinates Cartesian. |
| Select an unmarked rectangle from `(-1, -2)` to `(3, 2)` and declare its coordinates Cartesian. | The emitted minimum corner is `(-1, -2, 0)` m. |

These assertions inspect generated XML in memory. The
[building obstruction showcase check](check-followup-showcases.md#building-obstruction)
exercises the converted object in the radio model. [Run commands](README.md#running-the-checks)
