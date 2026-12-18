// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.node.vdes;

import inet.applications.ais.AisReporting;
import inet.applications.ais.AisVesselTracker;
import inet.applications.contract.IApp;
import inet.common.lifecycle.NodeStatus;
import inet.linklayer.ais.AisMac;
import inet.linklayer.vdes.VdesTransmissionCoordinator;
import inet.linklayer.vdes.asm.AsmMac;
import inet.linklayer.vdes.sat.VdeSatMac;
import inet.linklayer.vdes.ter.VdeTerMac;
import inet.mobility.contract.IMobility;
import inet.physicallayer.wireless.ais.AisRadioPort;
import inet.physicallayer.wireless.vdes.AsmRadioPort;
import inet.physicallayer.wireless.vdes.VdeSatRadioPort;
import inet.physicallayer.wireless.vdes.VdeTerRadioPort;
import inet.power.contract.IEnergyStorage;

// Combines AIS and ASM with optional terrestrial and satellite VDE on shared equipment.
// Enable each VDE service before adding its application. For each enabled application
// set the corresponding submodule typename. Use a common UTC epoch across all
// participating stations.
//
module VdesVessel
{
    parameters:
        int mmsi; // Maritime Mobile Service Identity. Assign a unique value to each station.
        int utcEpochSeconds = default(enableSat ? 946684800 : 0); // Unix seconds at simulation time zero. Use a common value across stations.
        bool vdesEquipment = true; // Mark this station for same-equipment handling by the VDES medium.
        bool hasAisApp = default(false); // Add the AIS application specified by aisApp.typename.
        bool hasAsmApp = default(false); // Add the ASM application specified by asmApp.typename.
        bool enableTer = default(false); // Instantiate the terrestrial VDE MAC and radio port.
        bool enableSat = default(false); // Instantiate the satellite VDE MAC and radio port.
        bool enableSatSharing = default(false); // Enable shared satellite access and terrestrial channel monitoring.
        bool hasTerApp = default(false); // Add terApp when enableTer is true. Set terApp.typename.
        bool hasSatApp = default(false); // Add satApp when enableSat is true. Set satApp.typename.
        bool enableTracker = default(false); // Add a local tracker for reports decoded by this station.
        string aisProfile @enum("scripted","classA","shore") = default("classA"); // AIS access profile. The shore profile also sets the ASM and terrestrial station roles.
        string aisReceptionModel @enum("threshold","gmsk") = default("threshold"); // Select threshold or GMSK probability decisions for AIS reception.
        string radioMediumModule = default("^.^.^.radioMedium"); // Path to the shared medium as resolved by the radio.
        string geographicCoordinateSystemModule = default("^.^.geographicCoordinateSystem"); // Path to the coordinate system mapping scene positions to geographic coordinates.
        terRadio.*.energySourceModule = default("^.^.energyStorage");
        satRadio.*.energySourceModule = default("^.^.energyStorage");
        asmRadio.*.energySourceModule = default("^.^.energyStorage");
        @networkNode;
        @display("i=misc/containership");
    submodules:
        status: NodeStatus;
        energyStorage: <default("")> like IEnergyStorage if typename != "" {
            @display("p=100,100;is=s");
        }
        mobility: <default("StationaryMobility")> like IMobility;
        coordinator: VdesTransmissionCoordinator {
            asmMacModule = default("^.asmMac");
            terMacModule = parent.enableTer ? "^.terMac" : "";
            satMacModule = parent.enableSat ? "^.satMac" : "";
            historyRetention = default(parent.enableSat ? 2400ms : 134ms);
        }
        reporting: AisReporting {
            mobilityModule = "^.mobility";
            geographicCoordinateSystemModule = parent.geographicCoordinateSystemModule;
            mmsi = parent.mmsi;
            utcEpoch = parent.utcEpochSeconds * 1s;
        }
        tracker: AisVesselTracker if enableTracker;
        aisApp: <default("")> like IApp if hasAisApp;
        asmApp: <default("")> like IApp if hasAsmApp;
        terApp: <default("")> like IApp if enableTer && hasTerApp;
        satApp: <default("")> like IApp if enableSat && hasSatApp;
        aisMac: AisMac {
            profile = parent.aisProfile;
            utcEpoch = parent.utcEpochSeconds * 1s;
            transmissionCoordinatorModule = default("^.coordinator");
        }
        asmMac: AsmMac {
            sourceId = parent.mmsi;
            shore = parent.aisProfile == "shore";
            utcEpochSeconds = parent.utcEpochSeconds;
            radioPortModule = "^.asmRadio";
            reportingModule = "^.reporting";
            transmissionCoordinatorModule = "^.coordinator";
        }
        terMac: VdeTerMac if enableTer {
            role = parent.aisProfile == "shore" ? "shore" : "ship";
            stationId = parent.mmsi;
            utcEpochSeconds = parent.utcEpochSeconds;
            reportingModule = "^.reporting";
            transmissionCoordinatorModule = "^.coordinator";
            radioPortModule = "^.terRadio";
            monitorForSatelliteSharing = parent.enableSatSharing;
        }
        radio: AisRadioPort {
            mobilityModule = "^.^.^.mobility";
            radioMediumModule = parent.radioMediumModule;
            receptionModel = parent.aisReceptionModel;
            receiverRadioType = "VdesCoSiteRadio";
            receiver[*].transmissionCoordinatorModule = "^.^.coordinator";
            receiver[*].vdesService = 0;
        }
        satMac: VdeSatMac if enableSat {
            utcEpochSeconds = parent.utcEpochSeconds;
            stationId = parent.mmsi;
            radioPortModule = "^.satRadio";
            transmissionCoordinatorModule = "^.coordinator";
            enableSharing = parent.enableSatSharing;
        }
        satRadio: VdeSatRadioPort if enableSat {
            satellite = false;
            enableSharing = parent.enableSatSharing;
            mobilityModule = "^.^.^.mobility";
            radioMediumModule = parent.radioMediumModule;
            receiverRadioType = "VdesCoSiteRadio";
            receiver.transmissionCoordinatorModule = "^.^.coordinator";
            receiver.vdesService = 3;
            sharedReceiver.transmissionCoordinatorModule = "^.^.coordinator";
            sharedReceiver.vdesService = 3;
        }
        asmRadio: AsmRadioPort {
            mobilityModule = "^.^.^.mobility";
            radioMediumModule = parent.radioMediumModule;
            receiverRadioType = "VdesCoSiteRadio";
            receiver[*].transmissionCoordinatorModule = "^.^.coordinator";
            receiver[*].vdesService = 1;
        }
        terRadio: VdeTerRadioPort if enableTer {
            mobilityModule = "^.^.^.mobility";
            radioMediumModule = parent.radioMediumModule;
            transmissionCoordinatorModule = "^.^.coordinator";
        }
    connections allowunconnected:
        aisApp.socketOut --> aisMac.appIn if hasAisApp;
        aisMac.appOut --> aisApp.socketIn if hasAisApp;
        asmApp.socketOut --> asmMac.appIn if hasAsmApp;
        asmMac.appOut --> asmApp.socketIn if hasAsmApp;
        terApp.socketOut --> terMac.appIn if enableTer && hasTerApp;
        terMac.appOut --> terApp.socketIn if enableTer && hasTerApp;
        satApp.socketOut --> satMac.appIn if enableSat && hasSatApp;
        satMac.appOut --> satApp.socketIn if enableSat && hasSatApp;
        aisMac.radioOut --> radio.transmitIn;
        aisMac.reportOut --> reporting.receiveIn;
        asmMac.transmitOut --> asmRadio.transmitIn;
        terMac.radioOut --> terRadio.transmitIn if enableTer;
        satMac.radioOut --> satRadio.transmitIn if enableSat;
        satRadio.receiveOut --> satMac.radioIn if enableSat;
        satRadio.sharedReceiveOut --> satMac.sharedRadioIn if enableSat && enableSatSharing;
        terRadio.receiveOut[2] --> terMac.radioIn++ if enableTer;
        terRadio.receiveOut[3] --> terMac.radioIn++ if enableTer;
        for i=0..1 {
            radio.receiveOut[i] --> aisMac.receiveIn[i];
            asmRadio.receiveOut[i] --> asmMac.receiveIn[i];
            terRadio.receiveOut[i] --> terMac.radioIn++ if enableTer;
        }
}
