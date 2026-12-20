// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.node.vdes;

import inet.applications.contract.IApp;
import inet.common.lifecycle.NodeStatus;
import inet.linklayer.vdes.sat.VdeSatMac;
import inet.mobility.contract.IMobility;
import inet.physicallayer.wireless.vdes.VdeSatRadioPort;

// Models a satellite with a VDE radio port and a satellite-role MAC. Use
// VdesSatelliteRadioMedium for visibility and path loss and align the UTC epoch with the
// vessels. An optional application can exchange data through the satellite service.
//
module VdesSatellite
{
    parameters:
        string radioMediumModule = default("^.^.^.radioMedium"); // Path to the shared medium as resolved by the radio.
        int utcEpochSeconds = default(946684800); // Unix seconds at simulation time zero. Use a common value across stations.
        bool enableBulletin = default(true); // Enable satellite bulletin transmission.
        bool enableSharing = default(false); // Enable use of the additional shared satellite channels.
        bool hasSatApp = default(false); // Add the satellite application specified by satApp.typename.
        @networkNode;
        @vdesSatellite;
        @display("bgb=540,470;i=maritime/satellite");
        @figure[applicationLayer](type=rectangle; pos=200,15; size=320,130; lineColor=#808080; cornerRadius=5; fillColor=#ffff00; fillOpacity=0.08);
        @figure[applicationLayer.title](type=text; pos=515,20; anchor=ne; text="application layer");
        @figure[linkLayer](type=rectangle; pos=200,165; size=320,130; lineColor=#808080; cornerRadius=5; fillColor=#0080ff; fillOpacity=0.08);
        @figure[linkLayer.title](type=text; pos=515,170; anchor=ne; text="link layer");
        @figure[physicalLayer](type=rectangle; pos=200,315; size=320,135; lineColor=#808080; cornerRadius=5; fillColor=#00ff00; fillOpacity=0.08);
        @figure[physicalLayer.title](type=text; pos=515,320; anchor=ne; text="physical layer");
    gates:
        input satIn; // Scripted input to the satellite MAC.
        output satOut; // Raw output from the satellite MAC.
    submodules:
        status: NodeStatus {
            @display("p=100,80;is=s");
        }
        mobility: <default("StationaryMobility")> like IMobility {
            @display("p=100,160;is=s");
        }
        satApp: <default("")> like IApp if hasSatApp {
            @display("p=360,85");
        }
        satMac: VdeSatMac {
            satellite = true;
            enableBulletin = parent.enableBulletin;
            enableSharing = parent.enableSharing;
            utcEpochSeconds = parent.utcEpochSeconds;
            radioPortModule = "^.satRadio";
            @display("p=360,235");
        }
        satRadio: VdeSatRadioPort {
            satellite = true;
            enableSharing = parent.enableSharing;
            mobilityModule = "^.^.^.mobility";
            radioMediumModule = parent.radioMediumModule;
            @display("p=360,385");
        }
    connections allowunconnected:
        satApp.socketOut --> satMac.appIn if hasSatApp;
        satMac.appOut --> satApp.socketIn if hasSatApp;
        satIn --> satMac.scriptedIn;
        satMac.radioOut --> satRadio.transmitIn;
        satRadio.receiveOut --> satMac.radioIn;
        satRadio.sharedReceiveOut --> satMac.sharedRadioIn if enableSharing;
        satMac.rawOut --> satOut;
}
