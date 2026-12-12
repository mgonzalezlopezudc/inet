# Observation forwarding over VDE-TER

The `VdeTer` configuration runs the stationary composition from the [example](../../examples/maritimegatewayvde/README.md).

The [coastal observatory comparison](../maritimegateway/SurfaceObservatory.md) uses a common workload and service window across wired UDP and VDE-TER runs.

The underwater sensor sends an observation via acoustic UDP. The ship
submits a Message 92 on a RAC resource, the base station sends Message 13
on ASC, and the shore UDP sink receives the record from the base station.

| Module | Scalar | Meaning |
|---|---|---|
| `ship.terApp` | `submitted` | Requests handed to the TER socket |
| `ship.terApp` | `completedSuccess`, `completedFailure` | Terminal socket results |
| `ship.terApp` | `outstanding` | Submitted requests awaiting a terminal result |
| `baseStation.terApp` | `handedOff` | Valid received records handed to the shore UDP bridge |
| `shore.app[0]` | `unique` | Distinct observations received at the final sink |

The 24 s showcase yielded one submission, one successful completion, zero
failures, zero outstanding requests and one unique record in each of five
debug runs using seed sets 0 through 4. The [gateway protocol test](../../tests/protocol/maritime/vde-ter-gateway.md)
also exercises loss between the base station and the sink and loss of the
reverse acknowledgment. The observation data and node positions are synthetic.

Open [VdeTer.anf](VdeTer.anf) after running the configuration to chart the
six counters. The chart averages each counter over the available runs.

## Bulk observatory

The [bulk configurations](bulk-observatory.ini) send a 320 B object in two
segments over the same acoustic UDP and acknowledged TER path. Each
segment carries the object's original generation time. The shore app
reassembles the object and checks its CRC and age.

```sh
inet --debug -u Cmdenv -f bulk-observatory.ini -c BulkTer
```

Use the other configuration names to run the shore expiry and unbound
port controls. The following counts matched in seed-zero debug and
release runs.

| Configuration | TER completions | Base-station handoffs | Complete objects | Expired objects |
|---|---:|---:|---:|---:|
| `BulkTer` | 2 | 2 | 1 | 0 |
| `BulkTerShoreExpiry` | 2 | 2 | 0 | 1 |
| `BulkTerUnboundShorePort` | 2 | 2 | 0 | 0 |
