# INET SUMO traffic control at a glance

Can a roadside message change how cars move when only some of them have radios? The plan adds the pieces needed to study that question. SUMO simulates all road traffic. INET creates wireless hosts for selected cars, simulates whether messages reach them, and passes eligible requests back to SUMO. [Detailed implementation plan](inet-sumo-traffic-control.md)

## Who gets a radio?

A scenario can select vehicles by SUMO ID or type and set an equipment rate. A rate of 50% gives each eligible vehicle a one-in-two chance of getting a host. The equipment seed and vehicle ID determine the choice for the whole trip. With the crossing example's seed, `northCar` gets a Wi-Fi host and `eastCar` remains background traffic. Both still drive and contribute to traffic in SUMO.

```mermaid
flowchart LR
    Traffic["SUMO simulates both cars"] --> North["northCar has an INET Wi-Fi host"]
    Traffic --> East["eastCar stays in background traffic"]
    Unit["Roadside unit"] -->|"UDP advisory over Wi-Fi"| North
```

## What the approaching car learns

Two vehicles can share an incoming lane and face different signals if one goes straight and the other turns. SUMO identifies the movement each car is approaching and how far away it is. The roadside unit sends the signal state for the junction and the expected time of the next phase switch. An equipped car uses its own movement to pick the relevant signal from the message. An actuated signal can revise its switch estimate as traffic changes.

In the planned crossing example, the roadside unit sends one advisory at 135 ms using the 100 ms traffic snapshot. `northCar` is 30.8 m from the signal in that snapshot, and its movement has a green light. At 8.0 m/s the car estimates it can reach the junction before the advertised switch. If the advisory arrives fresh before 200 ms, the car can request that speed for a short interval. INET publishes the 200 ms snapshot before submitting the request. The 300 ms snapshot is the first that can show the change. [Crossing example and checks](inet-sumo-traffic-control.md#commit-sequence)

```mermaid
sequenceDiagram
    participant R as Roadside unit
    participant C as Equipped car
    participant I as INET traffic manager
    participant S as SUMO
    R->>C: Send at 135 ms with signal data from 100 ms
    C->>I: Queue speed request after receipt, before 200 ms
    S-->>I: Traffic snapshot at 200 ms
    I->>S: Submit speed request after publishing the snapshot
    S-->>I: First sample that can show the response at 300 ms
```

## Two other ways to change traffic

- **Give one car a detour.** At a fork, an application can request an alternate route to the destination while its car is still on the approach road. If the car has reached the junction or passed the fork by the time the request is due, INET drops the outdated request.
- **Let a queue influence the next signal phase.** A detector reports stopped vehicles on an approach. In the planned test, an intersection controller sees a car waiting on red and requests the start of the yellow phase for the approach currently on green. SUMO runs the authored yellow and all-red intervals before giving the waiting approach green.

## What the checks will show

The crossing showcase compares a car that acts on the message, a car that receives it with the response disabled, and a car on a different Wi-Fi channel that misses it. The comparison records delivery and message age alongside trip duration and waiting time. Direct SUMO probes already produced 8.0 m/s at 300 ms when the speed command was applied, and 8.52 m/s without it. The planned INET runs will check whether actual packet delivery and step-boundary submission reproduce that difference. The detour and signal clearance were also exercised directly in SUMO. [Observed SUMO results](inet-sumo-traffic-control.md#direct-sumo-observations) · [Planned INET verification](inet-sumo-traffic-control.md#verification-and-delivery)

| Commits | What they deliver |
| --- | --- |
| C1–C3 | Select equipped vehicles by ID, equipment rate, and vehicle type. |
| C4–C5 | Expose the car's lane and upcoming movement, plus the controller's current phase and next switch estimate. |
| C6–C9 | Reuse the step-boundary queue for detours and signal phase requests, with lane-area detector readings for the controller. |
| C10–C11 | Add the advisory sender and receiver and demonstrate their effect at the crossing. |
