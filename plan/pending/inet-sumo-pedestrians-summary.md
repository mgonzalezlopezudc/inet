# Pedestrians in INET SUMO at a glance

In the crossing showcase, SUMO moves `walker` along the sidewalk, waits for the signal, and takes the pedestrian across the road. INET can show `walker` as a marker or equip the pedestrian with a Wi-Fi host. [Detailed implementation plan](inet-sumo-pedestrians.md) · [Crossing showcase](../../showcases/mobility/sumo/doc/index.rst)

## From a SUMO pedestrian to an INET host

With pedestrian sampling enabled, INET reads the pedestrian's location, heading, and speed alongside the vehicle and signal state at each traffic step. A marker shows an unequipped pedestrian on the canvas. For an equipped pedestrian, the host's antenna uses the latest sampled pose. SUMO still determines where people walk and when they stop. [Sampling and mobility design](inet-sumo-pedestrians.md#design-and-commit-sequence)

```mermaid
flowchart LR
    S["SUMO moves the pedestrian"] --> T["INET reads the pedestrian at each traffic step"]
    T -->|"Unequipped"| M["Pedestrian marker on the canvas"]
    T -->|"Equipped"| H["Pedestrian host and Wi-Fi antenna"]
    H -->|"UDP beacon over Wi-Fi"| R["Roadside receiver"]
```

The first version covers walking and stops on foot. Waiting to board a vehicle counts as part of the ride and supplies no pedestrian pose. A dynamically equipped host appears with its first usable sample and stays through a stop at the signal. INET removes it when the sample disappears, for example at the end of the walk, and creates a fresh host if a usable sample returns. A predefined host takes precedence over dynamic creation for the same person. It uses its configured pose until the first sample, then holds its last sampled pose and reports zero speed whenever the sample is absent. [Host lifetime in the plan](inet-sumo-pedestrians.md#design-and-commit-sequence)

## Follow `walker` through the crossing

The crossing checks with SUMO 1.25.0 and 100 ms traffic steps found matching departure and arrival times and 430 matching pedestrian samples through both the TraCI connection and the embedded SUMO library. [Verification procedure](../../tests/misc/sumo/check-followup-showcases.md#pedestrian-crossing)

| Time | SUMO observation | Equipped INET showcase |
| --- | --- | --- |
| 1.1 s | `walker` first appears at `(55.2, 78.0)` m and is stationary. | The host appears with its antenna at the sampled position. |
| 1.2 s | `walker` is moving along the approach. | The host takes the next sampled pose. |
| 20.0 s | `walker` is stopped in the waiting area. | The same host stays in place. |
| 26.1 s | `walker` enters the controlled crossing. | The host follows onto the crossing. |
| 44.1 s | `walker` arrives and leaves the active sample list. | INET removes the host and its radio. |

In `PedestrianBeacon`, the application sends one UDP beacon at 1.135 s using the position from 1.1 s. The nearby roadside unit receives it before the next traffic step at 1.2 s. In `PedestrianBeaconNoDelivery`, the roadside unit listens on channel 6 while `walker` still transmits on channel 1. Both runs and `PedestrianMarkers` produced the same SUMO traces for people, vehicles, and signals. [Verification procedure](../../tests/misc/sumo/check-followup-showcases.md#pedestrian-crossing)

## What each commit adds

| Commit | What a modeler gets |
| --- | --- |
| C1 | Turn on pedestrian sampling alongside vehicle and signal observations. |
| C2 | Bind a host placed in the scenario to a specific SUMO pedestrian. |
| C3 | Give selected pedestrians hosts that appear and disappear with usable samples. |
| C4 | Draw unequipped pedestrians on the crossing canvas. |
| C5 | Run the roadside beacon showcase and compare delivery across Wi-Fi channels. |
