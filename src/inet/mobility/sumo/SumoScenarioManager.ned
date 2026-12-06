//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.mobility.sumo;

import inet.common.SimpleModule;

// Owns one SUMO session and commits its traffic snapshot at every native step.
simple SumoScenarioManager extends SimpleModule
{
    parameters:
        string backend @enum("traci","embedded") = default("traci");
        string sumoExecutable = default("sumo"); // Headless executable, resolved via PATH if no directory is given
        string sumoConfiguration; // SUMO configuration file, relative to the simulation working directory
        int sumoSeed = default(42);
        int traciPort = default(0); // Zero selects an available port
        string trafficLightIds = default(""); // Space-separated controllers to sample at each step
        bool observeVehicleLanes = default(false); // Sample the current edge, lane, and next controlled movement
        bool observePedestrians = default(false); // Sample on-foot poses and all person trip events
        bool observeTrafficLightTiming = default(false); // Sample the program, phase, and next switch for trafficLightIds
        string laneAreaDetectorIds = default(""); // Space-separated SUMO E2 detectors to sample at each step
        @class(SumoScenarioManager);
        @signal[stepCompleted](type=simtime_t);
        @display("i=block/control");
}
