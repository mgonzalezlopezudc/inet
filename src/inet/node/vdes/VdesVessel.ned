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
        @display("bgb=1080,520;i=maritime/cargo");
        @figure[applicationLayer](type=rectangle; pos=200,15; size=860,155; lineColor=#808080; cornerRadius=5; fillColor=#ffff00; fillOpacity=0.08);
        @figure[applicationLayer.title](type=text; pos=1055,20; anchor=ne; text="application layer");
        @figure[linkLayer](type=rectangle; pos=200,190; size=860,140; lineColor=#808080; cornerRadius=5; fillColor=#0080ff; fillOpacity=0.08);
        @figure[linkLayer.title](type=text; pos=1055,195; anchor=ne; text="link layer");
        @figure[physicalLayer](type=rectangle; pos=200,350; size=860,145; lineColor=#808080; cornerRadius=5; fillColor=#00ff00; fillOpacity=0.08);
        @figure[physicalLayer.title](type=text; pos=1055,355; anchor=ne; text="physical layer");
    submodules:
        status: NodeStatus {
            @display("p=100,80;is=s");
        }
        energyStorage: <default("")> like IEnergyStorage if typename != "" {
            @display("p=100,240;is=s");
        }
        mobility: <default("StationaryMobility")> like IMobility {
            @display("p=100,160;is=s");
        }
        coordinator: VdesTransmissionCoordinator {
            asmMacModule = default("^.asmMac");
            terMacModule = parent.enableTer ? "^.terMac" : "";
            satMacModule = parent.enableSat ? "^.satMac" : "";
            historyRetention = default(parent.enableSat ? 2400ms : 134ms);
            @display("p=100,340;is=s");
        }
        reporting: AisReporting {
            mobilityModule = "^.mobility";
            geographicCoordinateSystemModule = parent.geographicCoordinateSystemModule;
            mmsi = parent.mmsi;
            utcEpoch = parent.utcEpochSeconds * 1s;
            @display("p=260,65");
        }
        tracker: AisVesselTracker if enableTracker {
            @display("p=260,135");
        }
        aisApp: <default("")> like IApp if hasAisApp {
            @display("p=390,95");
        }
        asmApp: <default("")> like IApp if hasAsmApp {
            @display("p=580,95");
        }
        terApp: <default("")> like IApp if enableTer && hasTerApp {
            @display("p=770,95");
        }
        satApp: <default("")> like IApp if enableSat && hasSatApp {
            @display("p=960,95");
        }
        aisMac: AisMac {
            profile = parent.aisProfile;
            utcEpoch = parent.utcEpochSeconds * 1s;
            transmissionCoordinatorModule = default("^.coordinator");
            @display("p=390,260");
        }
        asmMac: AsmMac {
            sourceId = parent.mmsi;
            shore = parent.aisProfile == "shore";
            utcEpochSeconds = parent.utcEpochSeconds;
            radioPortModule = "^.asmRadio";
            reportingModule = default("^.reporting");
            transmissionCoordinatorModule = "^.coordinator";
            @display("p=580,260");
        }
        terMac: VdeTerMac if enableTer {
            parameters:
                role = parent.aisProfile == "shore" ? "shore" : "ship";
                stationId = parent.mmsi;
                utcEpochSeconds = parent.utcEpochSeconds;
                reportingModule = default("^.reporting");
                transmissionCoordinatorModule = "^.coordinator";
                radioPortModule = "^.terRadio";
                monitorForSatelliteSharing = parent.enableSatSharing;
                @display("p=770,260");
            gates:
                radioIn[4];
        }
        radio: AisRadioPort {
            mobilityModule = "^.^.^.mobility";
            radioMediumModule = parent.radioMediumModule;
            receptionModel = parent.aisReceptionModel;
            receiverRadioType = "VdesCoSiteRadio";
            receiver[*].transmissionCoordinatorModule = "^.^.coordinator";
            receiver[*].vdesService = 0;
            @display("p=390,425");
        }
        satMac: VdeSatMac if enableSat {
            utcEpochSeconds = parent.utcEpochSeconds;
            stationId = parent.mmsi;
            radioPortModule = "^.satRadio";
            transmissionCoordinatorModule = "^.coordinator";
            enableSharing = parent.enableSatSharing;
            @display("p=960,260");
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
            @display("p=960,425");
        }
        asmRadio: AsmRadioPort {
            mobilityModule = "^.^.^.mobility";
            radioMediumModule = parent.radioMediumModule;
            receiverRadioType = "VdesCoSiteRadio";
            receiver[*].transmissionCoordinatorModule = "^.^.coordinator";
            receiver[*].vdesService = 1;
            @display("p=580,425");
        }
        terRadio: VdeTerRadioPort if enableTer {
            mobilityModule = "^.^.^.mobility";
            radioMediumModule = parent.radioMediumModule;
            transmissionCoordinatorModule = "^.^.coordinator";
            @display("p=770,425");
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
        // The MAC controls the lower and upper data radios through inputs 0 and 1.
        terRadio.receiveOut[2] --> terMac.radioIn[0] if enableTer;
        terRadio.receiveOut[3] --> terMac.radioIn[1] if enableTer;
        for i=0..1 {
            radio.receiveOut[i] --> aisMac.receiveIn[i];
            asmRadio.receiveOut[i] --> asmMac.receiveIn[i];
            terRadio.receiveOut[i] --> terMac.radioIn[2 + i] if enableTer;
        }
}
