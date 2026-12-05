# SUMO building footprints

Convert the selected rectangle from SUMO's Cartesian network coordinates to
an INET cuboid. The command can be run from this directory.

```sh
python3 convert-buildings.py buildings.poly.xml buildings.xml \
    --id warehouse --height 12 --material concrete
```

For an unmarked polygon, add `--cartesian` after confirming its coordinates
are in the SUMO network's metre-based coordinate system. Supply `--id` once
per footprint when converting more than one building.

Run `General` and `Obstructed` in Cmdenv. Both configurations transmit the
same UDP broadcast. The first provides a clear path, and the second puts the
cuboid between the two antennas. `ViewBuilding` displays the cuboid in Qtenv.
