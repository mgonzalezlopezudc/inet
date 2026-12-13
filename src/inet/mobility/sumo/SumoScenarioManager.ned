//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.mobility.sumo;

import inet.common.SimpleModule;

//
// Coordinates lock-step co-simulation between OMNeT++ and a SUMO traffic simulation.
//
// Opens one SUMO session per process (using either an out-of-process TraCI
// connection or the optional in-process embedded backend), checks that SUMO
// starts at t=0 with a positive whole-millisecond step length, and advances
// SUMO at every step boundary. On each step, it validates incoming states,
// collects any enabled pedestrian, vehicle type, traffic light, and detector
// observations, commits an immutable snapshot, updates bound ~SumoMobility and
// ~SumoPedestrianMobility modules, emits `stepCompleted`, and submits queued
// vehicle speed, reroute, and traffic light phase commands.
//
// @see ~SumoMobility, ~SumoPedestrianMobility, ~SumoNodeManager, ~SumoPhysicalEnvironment
//
simple SumoScenarioManager extends SimpleModule
{
    parameters:
        string backend @enum("traci","embedded") = default("traci"); // SUMO session backend: "traci" launches SUMO over TraCI, "embedded" uses the SumoEmbedded feature
        string sumoExecutable = default("sumo"); // Headless SUMO executable path or name for the TraCI backend (resolved via PATH if no directory is given)
        string sumoConfiguration; // Path to the SUMO .sumocfg file, resolved relative to the simulation working directory
        int sumoSeed = default(42); // Random seed passed to SUMO
        int traciPort = default(0); // TCP port for the TraCI connection; 0 selects an available ephemeral port automatically
        string trafficLightIds = default(""); // Space-separated SUMO traffic light controller IDs sampled at each step
        bool observeVehicleLanes = default(false); // Enables sampling of each vehicle's current edge, lane, lane position, and next controlled signal
        bool observePedestrians = default(false); // Enables sampling of active pedestrian poses and person departure/arrival events
        bool observeTrafficLightTiming = default(false); // Enables sampling of the active program, phase index, and next switch time for controllers in trafficLightIds
        string laneAreaDetectorIds = default(""); // Space-separated SUMO E2 lane-area detector IDs whose vehicle and halting counts are sampled at each step
        @class(SumoScenarioManager);
        @signal[stepCompleted](type=simtime_t);
        @display("i=block/control");
}
