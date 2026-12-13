package inet.examples.aiscosimulation;

import inet.applications.aiscosimulation.MaritimeCoSimulationCoordinator;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.mobility.single.ExternalSegmentMobility;

// Counts motion updates at the boundaries of externally supplied segments.
//
simple ObservedExternalSegmentMobility extends ExternalSegmentMobility
{
    parameters:
        @statistic[mobilityUpdates](source=count(mobilityStateChanged); record=vector); // Cumulative number of mobility change notifications.
}

// Exercises controller-driven mobility independently of radio traffic. Each controlled
// vessel contributes one mobility instance.
//
network MaritimeMotionTest
{
    parameters:
        int fleetSize = default(1); // Number of vessels in the simulated fleet.
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem;
        mobility[fleetSize]: ObservedExternalSegmentMobility;
        coordinator: MaritimeCoSimulationCoordinator;
}
