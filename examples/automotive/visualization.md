# Following packets on the Qtenv canvas

Start in `showcases/wireless/itsg5` and run the following command in an
INET environment with a debug build and the relevant automotive features.

```sh
inet --debug -u Qtenv -c DenmLayers -r 0
```

Open the network's 2D canvas. Run until 0.8 s, then hover over the two
orange arrows. The roadside unit submitted one hazard warning (DENM).
The vehicle accepted it after 0.663 ms and the receiver after 1.079 ms.
The relay forwarded the packet outside the destination area, so it has no
orange arrow. The gold ring marks the **latest** forwarding dispatch.

![One warning with two service deliveries and several radio hops](../../showcases/wireless/itsg5/doc/figures/denm-layers.png)

The olive physical links and cyan MAC links use INET's existing link
visualizers. They show recent activity including other traffic. Use the
packet capture or event log to attribute an individual hop to a warning.
The curves above them join the origin to each accepting service. They
follow the stations as they move. Curvature and fading are drawing
choices, and the reported delays use simulation timestamps.

## Views to compare

Run the command above from the indicated directory, replacing the
configuration name. For the intersection and corridor add `-f intersection.ini`.
The SUMO views require the corresponding SUMO features and input files.

| Directory | Configuration | Pause near | What to look for |
| --- | --- | --- | --- |
| `showcases/wireless/itsg5` | `DenmGeoBroadcast` | 1.1 s | Repeating a warning increases submissions without another service acceptance. |
| Same | `CamMoving` | 1.2 s | One cooperative awareness message (CAM) reaches multiple stations. |
| `showcases/wireless/itsg5/sumo` | `IntersectionVisualized`, `CorridorPriorityVisualized` | 1.11 s, 2.01 s | Lane maps (MAPEM) and signal timing (SPATEM) have separate histories. |
| Same | `Profile1Visualized` | 0.84 s | The endpoints move with SUMO vehicles. |
| `showcases/wireless/itsg5/highway` | `HighwayEmbeddedVisualized` | 4.28 s | A short display lifetime keeps successive broadcasts legible. |
| `showcases/can/arbitration` | `PriorityArbitrationVisualized` | 10.5 ms | Compare arbitration bids, wins and losses with the latest transmitted and received IDs. |
| `examples/automotive/lin` | `NominalVisualized`, `MissingVisualized` | 11 ms | Compare a completed frame with the missing door response reported at the 10 ms slot boundary. |
| `showcases/flexray/scheduling` | `EarlierSlotOccupiedVisualized` | 85 ms | The latest frame carries its own slot and cycle. The controllers have since advanced. |
| `examples/automotive/someip` | `EchoVisualized`, `NoReplyVisualized` | 22 ms | Compare request and response names. Discovery can succeed even when a provider suppresses replies. |
| `examples/automotive/platform` | `DomainVisualized`, `DomainOutageVisualized`, `DomainCutSingleVisualized` | 813 ms | Follow the rear car's brake command and compare the two failure points. |

In a bus panel, orange marks the most recent event category. An outline
identifies the latest CAN or FlexRay transmitter or the LIN header source.
Each row has its own timestamp. A receiver can still show the previous
frame while the next one is being sent. Hover over a row for its source.
The FlexRay display samples live slot events across controllers. Use the
event recorder for a complete schedule or per-channel history.

In SOME/IP, each teal curve ends at a UDP socket delivery. A socket can
receive a message that the service later rejects. Check the message name
because the last server-to-client message can still be a discovery offer.

## Following a command across packet boundaries

![Brake warning, ECU, actuator and parallel Ethernet receipt](platform/domain-canvas.png)

The rear car's brake application creates a new CAN command. An OMNeT++
packet tree ID follows copies of the radio message only. The panel links
that trigger to the command using the packet supplied with
`brakeCommandSerial`. It matches the generation time in milliseconds and
serial in the eight-byte command at ECU release, gateway disposition,
actuator acceptance and Ethernet verification. Subsequent ECU events use
the released job ID. A new command clears the previous downstream rows.
The panel keeps only the latest command. An empty row means the panel has
seen no matching observation.

In the nominal run, the monitor verified its parallel Ethernet copy at
811.491 ms and the actuator accepted the FlexRay command at 812.146 ms.
With the actuator branch cut, the monitor can still succeed. Speed is a
separate mobility observation that can reflect other influences.

## Reusing the visualizers

For a network with an `IntegratedCanvasVisualizer` named `visualizer`,
enable one pair of application signals as follows.

```ini
*.visualizer.packetExchangeVisualizer.typename = "PacketExchangeCanvasVisualizer"
*.visualizer.packetExchangeVisualizer.displayExchanges = true
*.visualizer.packetExchangeVisualizer.moduleFilter = "**.app[0]"
*.visualizer.packetExchangeVisualizer.startSignal = "packetSent"
*.visualizer.packetExchangeVisualizer.endSignal = "packetReceived"
*.visualizer.packetExchangeVisualizer.displayDelays = true
*.visualizer.packetExchangeVisualizer.displayCounters = true
*.visualizer.packetExchangeVisualizer.panelPosition = "205 292"
```

If your network uses `IntegratedVisualizer` instead, insert
`canvasVisualizer` after `visualizer` in the paths above, for example
`*.visualizer.canvasVisualizer.packetExchangeVisualizer.displayDelays`.

Both signals must carry an INET `Packet` and come from modules inside
network nodes. Choose a start signal with one origin per tree. A retry
using the same tree replaces the previous start time. Use `senderFilter`
and `receiverFilter` for nodes, `packetFilter` for submitted packets and
`moduleFilter` for both signal sources. An empty `endSignal` gives a
sender pulse only. By default the layer keeps 512 submissions
(`maxSubmissions`) and draws the latest delivery for each of up to eight
directed pairs (`maxExchanges`). A match needs
a retained submission and a live origin. The counters survive fading.
Use result statistics for complete counts.

For several independent signal pairs, set `numPacketExchangeVisualizers`
on `IntegratedMultiCanvasVisualizer` and configure each
`packetExchangeVisualizer[i]`. Assign different `panelIndex` values to
separate the counters. The ITS preset `ItsPacketExchangeCanvasVisualizer`
groups CAM and DENM and adds MAPEM and SPATEM when
`displayIntersectionMessages` is enabled. Its child modules are named
`cam`, `denm`, `mapem` and `spatem`.

The integrated canvas also accepts `automotiveBusVisualizer` with type
`AutomotiveBusCanvasVisualizer` and `automotiveEventChainVisualizer` with
type `AutomotiveEventChainCanvasVisualizer`. Enable `displayBus` and select
`busType` (`CAN`, `LIN` or `FlexRay`), or enable `displayEventChain` and
configure the source paths for the domain-controller brake application.
The scene visualizer owns projection and animation speed. All three
observers use the configured subject and draw on the target canvas.
The integrated slots are empty by default. Use the original SUMO
configurations when reproducing experiments that depend on dynamically
allocated module IDs.
