// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.ais.vesselmobility;

import inet.common.geometry.common.IGeographicCoordinateSystem;
import inet.node.ais.AisShoreStation;
import inet.node.ais.AisVessel;
import inet.physicallayer.wireless.ais.AisRadioMedium;
import inet.visualizer.canvas.ais.AisVesselTooltipVisualizer;
import inet.visualizer.canvas.mobility.MobilityCanvasVisualizer;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;

// Displays vessel motion together with AIS information available at the selected
// receiver. Tooltips help compare current motion with the last received report.
//
network AisVesselMobilityShowcase
{
    parameters:
        int fleetSize = default(1); // Number of vessels in the simulated fleet.
        @display("bgb=840,460,#3e7891");
    submodules:
        geographicCoordinateSystem: <default("Wgs84AnchoredGeographicCoordinateSystem")> like IGeographicCoordinateSystem {
            parameters:
                @display("p=350,30");
        }
        radioMedium: AisRadioMedium {
            parameters:
                @display("p=100,30");
        }
        shore: AisShoreStation {
            parameters:
                mmsi = 1234500;
                @display("i=maritime/coaststation");
        }
        ship[fleetSize]: AisVessel {
            parameters:
                mmsi = 244001001 + index;
                @display("i=maritime/cargo");
        }
        sceneVisualizer: SceneCanvasVisualizer {
            parameters:
                viewScale = default("0.38 0.38");
                viewTranslation = default("40 75");
                @display("p=550,30");
        }
        mobilityVisualizer: MobilityCanvasVisualizer {
            parameters:
                @display("p=720,30");
        }
        vesselTooltipVisualizer: AisVesselTooltipVisualizer {
            parameters:
                vesselModuleVector = "ship";
                receiverReportingModule = "^.shore.reporting";
                @display("p=800,100");
        }
}
