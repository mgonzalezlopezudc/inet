package inet.examples.aiscosimulation;

import inet.applications.ais.measurement.AisMeasurementObserver;
import inet.applications.aiscosimulation.MaritimeCoSimulationCoordinator;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.node.ais.AisShoreStation;
import inet.node.ais.AisVessel;
import inet.physicallayer.wireless.ais.AisRadioMedium;

// Drives vessel motion from an external controller and records AIS observations. An
// optional extra vessel provides a source of reports for the controlled station.
//
network AisClosedLoop
{
    parameters:
        bool hasSource = default(false); // Add an extra AIS vessel as a report source.
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem;
        radioMedium: AisRadioMedium;
        shore: AisShoreStation {
            parameters:
                mmsi = 1234500;
                @display("i=maritime/coaststation");
        }
        ship[2]: AisVessel {
            parameters:
                mmsi = 244001001 + index;
                @display("i=maritime/cargo");
        }
        source: AisVessel if hasSource {
            parameters:
                mmsi = 244001003;
                @display("i=maritime/fishing");
        }
        measurement: AisMeasurementObserver;
        coordinator: MaritimeCoSimulationCoordinator;
}
