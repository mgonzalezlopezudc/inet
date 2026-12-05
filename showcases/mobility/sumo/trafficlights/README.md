# SUMO traffic lights

The south-to-east movement uses signal index 0. The west-to-north and
west-to-east movements share index 1. At 0.5 s the south movement is priority
green and the west movements are red. At 1.2 s the south movement is yellow.
At 1.8 s the south movement is red and both west movements are permissive green.

Run `General` in Qtenv to display these permissions. `NoSignalOverlay`
runs the same traffic with the collection and display of signal states disabled.

Regenerate the checked-in network from this directory with Eclipse SUMO 1.25.0.

```sh
netconvert --node-files roads.nod.xml --edge-files roads.edg.xml \
    --connection-files roads.con.xml --tllogic-files roads.tll.xml \
    --tls.group-signals --offset.disable-normalization true \
    --write-metadata false --output-file roads.net.xml
```
