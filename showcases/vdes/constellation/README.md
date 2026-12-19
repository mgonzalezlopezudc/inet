# Multi-Satellite LEO VDE-SAT Constellation and Pass Handover

This showcase demonstrates a two-satellite LEO VDE-SAT constellation (`sat[0]`
with `satelliteId = 1` covering `[0, 60 s)` and `sat[1]` with `satelliteId = 2`
covering `[60 s, 120 s)`) with automatic vessel pass handover, optional 3D
`VDE-SAT` sky arcs in `VdesOsgVisualizer`, and a BPv7 DTN ground relay.

## Running

```sh
cd showcases/vdes/constellation
inet --release -u Cmdenv -c ConstellationHandover -r 0
```

For the live 3D OpenSceneGraph view with luminous blue `VDE-SAT` pass arcs:

```sh
inet --release -u Qtenv -c Constellation3d -r 0
```
