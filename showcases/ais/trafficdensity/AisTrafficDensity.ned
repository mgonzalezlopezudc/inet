// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.ais.trafficdensity;

import inet.applications.ais.measurement.AisMeasurementObserver;
import inet.common.geometry.common.IGeographicCoordinateSystem;
import inet.mobility.contract.IMobility;
import inet.node.ais.AisShoreStation;
import inet.node.ais.AisVessel;
import inet.physicallayer.wireless.ais.AisRadioMedium;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;

// Allows a vessel's antenna to follow a separate trajectory from the mobility used to
// generate AIS reports.
//
module TrafficVessel extends AisVessel
{
    parameters:
        bool independentAntenna = default(false); // Add a separate mobility model for the antenna.
        string horizontalTrajectory = default(""); // Horizontal track specification for the vessel scenario.
        @display("i=maritime/cargo;is=vs");
    submodules:
        antennaMobility: <default("StationaryMobility")> like IMobility if independentAntenna {
            @display("p=100,240;is=s");
        }
}

// Allows the receiving antenna position to differ from the position reported by the shore
// station.
//
module TrafficShore extends AisShoreStation
{
    parameters:
        bool independentAntenna = default(false); // Add a separate mobility model for the antenna.
    submodules:
        antennaMobility: <default("StationaryMobility")> like IMobility if independentAntenna {
            @display("p=100,240;is=s");
        }
}

// Varies the number of reporting vessels sharing two AIS channels. Enable detailed
// measurements to relate receiver observations to individual transmissions.
//
network AisTrafficDensity
{
    parameters:
        int fleetSize; // Number of vessels in the simulated fleet.
        bool detailed = default(false); // Enable the observer that records individual AIS events.
    submodules:
        geographicCoordinateSystem: <default("Wgs84AnchoredGeographicCoordinateSystem")> like IGeographicCoordinateSystem {
            @display("p=60,35");
        }
        radioMedium: AisRadioMedium {
            @display("p=180,35");
        }
        shore: TrafficShore {
            parameters:
                mmsi = 1234500;
                @display("i=maritime/coaststation");
        }
        ship[fleetSize]: TrafficVessel {
            parameters:
                mmsi = 244001001 + index;
        }
        measurement: AisMeasurementObserver if detailed {
            @display("p=300,35");
        }
}

// Adds a canvas scene to the traffic density experiment for visual inspection of the
// fleet.
//
network AisTrafficDensityView extends AisTrafficDensity
{
    parameters:
        @display("bgb=1000,680,#d9eaf4");
    submodules:
        sceneVisualizer: SceneCanvasVisualizer {
            parameters:
                viewScale = default("0.7 0.7");
                viewTranslation = "55 100";
                @display("p=800,35");
        }
}
