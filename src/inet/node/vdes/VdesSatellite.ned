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
        @display("i=device/satellite");
    gates:
        input satIn; // Scripted input to the satellite MAC.
        output satOut; // Raw output from the satellite MAC.
    submodules:
        status: NodeStatus;
        mobility: <default("StationaryMobility")> like IMobility;
        satApp: <default("")> like IApp if hasSatApp;
        satMac: VdeSatMac {
            satellite = true;
            enableBulletin = parent.enableBulletin;
            enableSharing = parent.enableSharing;
            utcEpochSeconds = parent.utcEpochSeconds;
            radioPortModule = "^.satRadio";
        }
        satRadio: VdeSatRadioPort {
            satellite = true;
            enableSharing = parent.enableSharing;
            mobilityModule = "^.^.^.mobility";
            radioMediumModule = parent.radioMediumModule;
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
