// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.ais.space;

import inet.applications.ais.AisReporting;
import inet.applications.ais.measurement.AisMeasurementObserver;
import inet.common.geometry.common.IGeographicCoordinateSystem;
import inet.environment.contract.IPhysicalEnvironment;
import inet.linklayer.ais.AisMac;
import inet.mobility.contract.IMobility;
import inet.node.ais.AisVessel;
import inet.physicallayer.wireless.ais.AisRadioMedium;
import inet.physicallayer.wireless.ais.AisRadioPort;

// Listen on both AIS channels without scheduling any transmissions.
module AisFootprintMonitor
{
    parameters:
        int mmsi; // Identifies this listener in the observation file.
        @networkNode;
        @display("bgb=500,450;i=maritime/coaststation");
    submodules:
        mobility: <default("StationaryMobility")> like IMobility {
            @display("p=100,100;is=s");
        }
        reporting: AisReporting {
            mmsi = parent.mmsi;
            mobilityModule = "^.mobility";
            geographicCoordinateSystemModule = "";
            @display("p=320,85");
        }
        mac: AisMac {
            profile = "scripted";
            @display("p=320,225");
        }
        radio: AisRadioPort {
            mobilityModule = "^.^.^.mobility";
            radioMediumModule = "^.^.^.radioMedium";
            @display("p=320,365");
        }
    connections allowunconnected:
        mac.radioOut --> radio.transmitIn;
        mac.reportOut --> reporting.receiveIn;
        for i=0..1 {
            radio.receiveOut[i] --> mac.receiveIn[i];
        }
}

// The marker enables WGS84 visibility checks in VdeSatellitePathLoss.
module AisSatelliteMonitor extends AisFootprintMonitor
{
    parameters:
        @vdesSatellite;
        @display("i=maritime/satellite");
}

// Compare the local and combined footprints for the same position reports.
network AisFootprint
{
    parameters:
        int shipCount = default(2); // Number of simultaneous Class A sources.
        bool hasSatellite = default(true); // Add the space-based observer.
        bool hasHeadland = default(false); // Insert a physical obstacle in local Cartesian scenes.
        @display("bgb=570,340");
    submodules:
        geographicCoordinateSystem: <default("Wgs84EcefGeographicCoordinateSystem")> like IGeographicCoordinateSystem {
            @display("p=60,45;is=s");
        }
        physicalEnvironment: <default("PhysicalEnvironment")> like IPhysicalEnvironment if hasHeadland {
            @display("p=175,45;is=s");
        }
        radioMedium: AisRadioMedium {
            @display("p=410,45;is=s");
        }
        satellite: AisSatelliteMonitor if hasSatellite {
            mmsi = 244000003;
            @display("p=285,100");
        }
        coast[2]: AisFootprintMonitor {
            mmsi = 244000001 + index;
            @display("p=120,180,row,330");
        }
        ship[shipCount]: AisVessel {
            mmsi = 244001001 + index;
            @display("p=145,270,row,280;i=maritime/cargo");
        }
        measurement: AisMeasurementObserver {
            @display("p=520,45;is=s");
        }
}
