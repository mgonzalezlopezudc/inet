// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.node.ais;

import inet.applications.ais.AisReporting;
import inet.applications.ais.AisVesselTracker;
import inet.applications.contract.IApp;
import inet.common.lifecycle.NodeStatus;
import inet.linklayer.ais.AisMac;
import inet.mobility.contract.IMobility;
import inet.physicallayer.wireless.ais.AisRadioPort;

// Models a vessel reporting its motion over AIS. Select Class A or a Class B access
// profile and configure the mobility submodule. Enable the tracker to retain reports
// received from other vessels.
//
module AisVessel
{
    parameters:
        string profile @enum("classA","classBSo","classBCs") = default("classA"); // Station access profile controlling report scheduling and channel use.
        int mmsi; // Maritime Mobile Service Identity. Assign a unique value to each station.
        bool enableTracker = default(false); // Add a local tracker for reports decoded by this station.
        bool hasApp = default(false); // Instantiate the optional application. Configure app.typename when enabled.
        string radioMediumModule = default("^.^.^.radioMedium"); // Path to the shared medium as resolved by the radio.
        string geographicCoordinateSystemModule = default("^.^.geographicCoordinateSystem"); // Path to the coordinate system mapping scene positions to geographic coordinates.
        double utcEpoch @unit(s) = default(0s); // Unix time at simulation time zero, in seconds.
        @networkNode;
        @display("i=misc/containership");
    submodules:
        status: NodeStatus;
        mobility: <default("StationaryMobility")> like IMobility;
        reporting: AisReporting {
            parameters:
                mobilityModule = "^.mobility";
                geographicCoordinateSystemModule = parent.geographicCoordinateSystemModule;
                mmsi = parent.mmsi;
                utcEpoch = parent.utcEpoch;
        }
        tracker: AisVesselTracker if enableTracker;
        app: <default("")> like IApp if hasApp;
        mac: AisMac {
            parameters:
                profile = parent.profile;
                utcEpoch = parent.utcEpoch;
        }
        radio: AisRadioPort {
            parameters:
                mobilityModule = default("^.^.^.mobility");
                radioMediumModule = parent.radioMediumModule;
                carrierSense = parent.profile == "classBCs";
        }
    connections allowunconnected:
        app.socketOut --> mac.appIn if hasApp;
        mac.appOut --> app.socketIn if hasApp;
        mac.radioOut --> radio.transmitIn;
        mac.reportOut --> reporting.receiveIn;
        for i=0..1 {
            radio.receiveOut[i] --> mac.receiveIn[i];
        }
}
