# Scheduling work on one automotive ECU

The same processor load can produce different deadline misses. In this example,
preemption moves the foreground packet's departure from 8.5 ms to 4.5 ms. The
background job then misses its CPU deadline by 1 ms. Both schedules keep the
processor busy for 8 of the 12 simulated milliseconds.

The [network](EcuScheduling.ned) isolates an electronic control unit (ECU) from
link transmission and vehicle motion. It runs without SUMO. The
[workload](omnetpp.ini) uses illustrative service times chosen for simple
timing checks. They do not represent measurements of a particular ECU.

```mermaid
flowchart LR
    packet["8-byte packet at 2 ms"] -->|in| queue
    timer["Periodic release at 0 ms"] --> queue
    extra["Optional packet or LIN frame"] --> queue
    queue["Running and ready jobs<br/>bounded by capacity"] --> cpu["One fixed-priority CPU"]
    cpu -->|preempted job| queue
    cpu -->|background complete| done["Done"]
    cpu -->|foreground complete| output["FIFO output<br/>0.5 ms per packet"]
    output --> sink["Sink measures packet age"]
```

## Follow the two jobs

The periodic job needs 6 ms of CPU time and is due at 7 ms. The foreground
packet arrives at 2 ms, needs 2 ms and is due at 4 ms. With preemption enabled,
the CPU saves the 4 ms left on the periodic job, completes the foreground
job exactly on time and resumes the periodic job. Output service proceeds
independently while the CPU is busy.

```mermaid
sequenceDiagram
    participant B as Periodic job
    participant C as CPU
    participant F as Foreground job
    participant O as Output
    B->>C: 0 ms, start 6 ms of work
    F->>C: 2 ms, interrupt with 2 ms of work
    C->>O: 4 ms, CPU deadline met
    C->>B: 4 ms, resume with 4 ms left
    O-->>F: 4.5 ms, packet sent
    Note over B,C: 7 ms, periodic deadline missed
    C-->>B: 8 ms, complete
```

| Configuration | Foreground CPU completion | Packet sent | Job missing its CPU deadline |
|---|---:|---:|---|
| `Preemptive` | 4 ms | 4.5 ms | Periodic |
| `Nonpreemptive` | 8 ms | 8.5 ms | Foreground |
| `EqualPriority` | 8 ms | 8.5 ms | Foreground |

![CPU intervals, deadline misses and packet departures in two debug runs](schedule.png)

The figure reconstructs the first 10 ms from the release, preemption,
completion, miss and send vectors in debug run 0 of each configuration.
The red mark identifies the missed deadline. In panel B the periodic job
occupies the processor when the waiting packet misses its deadline. In both
runs the processor is idle during the final 2 ms omitted from the figure.

## Run and check the example

Build INET with the `AutomotiveGateway` feature and load the OMNeT++ and
INET environments. Run these commands in this directory for a debug build.
For a release build, omit `--debug`.

```sh
python3 check.py --debug --output /tmp/ecu-results
inet --debug -u Cmdenv -c Preemptive -r 0 --cmdenv-express-mode=false
```

The [check](check.py) runs each configuration once with seed 0. It compares
job IDs and event times, CPU utilization, response times and output latency
against the schedule. The sink independently measures packet age from the
original creation-time tag. Omit `--output` to discard the check's files.
Add `--plot schedule.png` to regenerate the figure with Matplotlib and the
OMNeT++ Python result analysis API.

| Additional case | Timing or boundary checked |
|---|---|
| `Repeated` | Three interruptions leave the original periodic job with exactly 6 ms of total CPU service. It finishes at 12 ms. |
| `Starved` | A waiting job misses its deadline at 4 ms even though it never runs during the 11 ms observation. |
| `InputFull` | The running job occupies the only CPU slot. The 2 ms arrival is dropped. |
| `OutputFull` | The second completed packet is dropped at 5 ms. The first leaves at 7 ms, freeing the slot for the simultaneous third completion. |
| `QueuedOutput` | With two output slots, the same three packets depart in order at 7, 11 and 15 ms. |
| `BackgroundEvent` | A packet at 1 ms triggers background work in place of the periodic timer. |
| `Instant` | Zero CPU and output times preserve the arrival timestamp. |
| `Shutdown`, `Crash` | Stopping aborts pending jobs and output. A packet arriving during downtime is ignored. Restart at 6 ms creates a fresh periodic job. |

## Use the ECU in a gateway

Set `gateway.hasProcessor = true` on a
[gateway scenario](../gateway/AutomotiveGateway.ned) to insert
[AutomotiveEcu](../../../src/inet/applications/automotive/gateway/AutomotiveEcu.ned)
between the CAN interface and its dispatcher. The module passes protocol registration
through `in` and `out` and forwards the original foreground packet, including
its tags. Configure `executionTime`, `priority` and `deadline` for foreground
traffic. Smaller priority numbers run first. Equal-priority jobs keep their
arrival order. A zero deadline disables checking. A miss is recorded once at
the due time and work continues.

Background jobs share `backgroundExecutionTime`, `backgroundPriority` and
`backgroundDeadline`. Set `period` above zero to release them starting
`startTime` after each startup. A packet on `backgroundIn` or a `linFrame`
signal also triggers one job. Set `backgroundSignalSourceModule` to a LIN
bus or a common parent module to receive signals from all its LIN buses.
Background work produces no output. The model assumes a single core,
fixed service demands and zero context-switch cost.

`capacity` counts running, suspended and waiting jobs. `outputCapacity`
includes any packet currently receiving output service. Either full buffer
rejects the new arrival. `ecuCompleted` counts CPU completions even when the
output overflows. `ecuSent` counts actual departures. Use the job IDs in the
event vectors or the `ECU event=` log lines to distinguish overflow before
execution from overflow after completion. `ecuResponseTime` ends at CPU
completion, `ecuLatency` ends at output, and `ecuBusy:timeavg` includes
downtime in the observation interval.
