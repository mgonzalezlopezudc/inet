# Native SUMO traffic-light timing

`SumoTrafficLightOffsetTiming.test` applies a fixed program with a 200 ms offset to the native traffic-light showcase's road network. At simulation time 1.1 s, the controller reports `Gr` and its next switch at 1.2 s. At 1.3 s the state is `yr` and the next switch is 1.7 s. The fixture checks the state and time in the same committed snapshot on both the TraCI and embedded backends.

The next switch is absolute SUMO simulation time. It can be a lower bound for an individual movement because some movements keep their state through a controller transition. `SumoTrafficLightTiming.test` checks the switch time at the sampling boundary and verifies the state-only snapshots with timing disabled. `SumoSynchronization.test` also verifies state-only snapshots with a scripted backend.
