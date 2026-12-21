// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.examples.ais;

import inet.common.geometry.common.IGeographicCoordinateSystem;
import inet.node.ais.AisShoreStation;
import inet.node.ais.AisVessel;
import inet.physicallayer.wireless.ais.AisRadioMedium;
import inet.visualizer.canvas.scene.SceneCanvasVisualizer;

// Combines a shore station and a configurable fleet on one AIS medium. The shared
// geographic coordinate system maps vessel motion to reported positions.
//
network AisHarbor
{
    parameters:
        int fleetSize = default(3); // Number of vessels in the simulated fleet.
        @display("bgb=900,480,#3e7891");
    submodules:
        geographicCoordinateSystem: <default("Wgs84AnchoredGeographicCoordinateSystem")> like IGeographicCoordinateSystem {
            parameters:
                @display("p=400,30");
        }
        radioMedium: AisRadioMedium {
            parameters:
                @display("p=150,30");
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
        // Keep the radio nodes' RNG group creation order.
        sceneVisualizer: SceneCanvasVisualizer {
            parameters:
                viewScale = default("0.25 0.25");
                viewTranslation = default("450 115");
                @display("p=680,30");
        }
}
