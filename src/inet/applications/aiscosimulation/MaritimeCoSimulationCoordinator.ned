package inet.applications.aiscosimulation;

import inet.common.SimpleModule;

// Exchanges vessel states and motion commands with an external controller over a
// loopback connection. Each vessel uses ExternalSegmentMobility with the same initial
// duration as stepTicks. The controller deadline limits real elapsed time while
// simulation time is paused.
//
simple MaritimeCoSimulationCoordinator extends SimpleModule
{
    parameters:
        string coordinateSystemModule = default("^.geographicCoordinateSystem"); // Path to the geographic coordinate system used for scene conversion.
        string mobilityModules = default(""); // Space-separated vesselId=modulePath pairs for the controlled vessels.
        int peerPort = default(-1); // TCP port of the external controller on the loopback interface.
        int stepTicks = default(-1); // Simulation ticks in one controller step. Match each vessel's initialDurationTicks.
        int steps = default(-1); // Number of motion steps to exchange with the controller.
        double deadline @unit(s) = default(5s); // Wall-clock timeout for communication with the external controller.
        bool forwardAisReports = default(false); // Include received AIS reports in the state sent to the controller.
        @class(MaritimeCoSimulationCoordinator);
        @display("i=maritime/cosim_bridge");
}
