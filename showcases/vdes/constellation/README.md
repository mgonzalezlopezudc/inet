# Multi-Satellite LEO VDE-SAT Constellation and Pass Handover

This showcase demonstrates a two-satellite LEO VDE-SAT constellation (`sat[0]`
with `satelliteId = 1` covering `[60, 120 s)` and `sat[1]` with `satelliteId = 2`
covering `[180, 240 s)`) with vessel pass handover and optional 3D
`VDE-SAT` sky arcs. The observation configuration also forwards a record through
the satellite receiver and a BPv7 ground relay to shore.

[One vessel, two passes, two deliveries](TWO-PASS.md) follows successive
readings from the same source through both satellites and shows how omitting
the second ground contact changes the shore result.

## Running

```sh
cd showcases/vdes/constellation
inet --release -u Cmdenv -c ConstellationHandover -r 0
inet --release -u Cmdenv -c ConstellationObservation -r 0
```

For the live 3D OpenSceneGraph view with luminous blue `VDE-SAT` pass arcs:

```sh
inet --release -u Qtenv -c Constellation3d -r 0
```

`ConstellationObservationMissedContact` closes the ground contact before the
record arrives; `ConstellationObservationExpired` expires the bundle before
the contact. Both should leave the shore sink's `unique` count at zero.
With OMNeT++ active and the release library built, run
`python3 -m unittest -v test_constellation` to check the delivery controls and
the corresponding 3D configurations. It also generates and runs a four-satellite
schedule with and without ground contacts; see `ORBIT-GENERATOR.md` for a
standalone invocation and the model's limitations.

The complementary [contact and backhaul study](NETWORK-STUDY.md) explores
satellite queues, shared beam resources and alternative coastal paths with
an explicitly simplified slot model.
