// SPDX-License-Identifier: LGPL-3.0-or-later
package inet.examples.ais;

import inet.applications.ais.measurement.AisMeasurementObserver;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.node.ais.AisShoreStation;
import inet.node.ais.AisVessel;
import inet.physicallayer.wireless.ais.AisRadioMedium;

// Runs a fleet with externally prepared motion and an optional observer for comparing
// transmissions with reception at selected stations.
//
network ImportedAisFleet
{
    parameters:
        int fleetSize; // Number of vessels in the simulated fleet.
        bool recordObservations = default(false); // Enable the observer for comparing AIS transmissions and receptions.
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem;
        radioMedium: AisRadioMedium;
        shore: AisShoreStation;
        ship[fleetSize]: AisVessel;
        measurement: AisMeasurementObserver if recordObservations;
}
