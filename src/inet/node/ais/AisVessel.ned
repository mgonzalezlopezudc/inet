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
        @display("bgb=650,470;i=maritime/cargo");
        @figure[applicationLayer](type=rectangle; pos=200,15; size=430,130; lineColor=#808080; cornerRadius=5; fillColor=#ffff00; fillOpacity=0.08);
        @figure[applicationLayer.title](type=text; pos=625,20; anchor=ne; text="application layer");
        @figure[linkLayer](type=rectangle; pos=200,165; size=430,130; lineColor=#808080; cornerRadius=5; fillColor=#0080ff; fillOpacity=0.08);
        @figure[linkLayer.title](type=text; pos=625,170; anchor=ne; text="link layer");
        @figure[physicalLayer](type=rectangle; pos=200,315; size=430,135; lineColor=#808080; cornerRadius=5; fillColor=#00ff00; fillOpacity=0.08);
        @figure[physicalLayer.title](type=text; pos=625,320; anchor=ne; text="physical layer");
    submodules:
        status: NodeStatus {
            @display("p=100,80;is=s");
        }
        mobility: <default("StationaryMobility")> like IMobility {
            @display("p=100,160;is=s");
        }
        reporting: AisReporting {
            parameters:
                mobilityModule = "^.mobility";
                geographicCoordinateSystemModule = parent.geographicCoordinateSystemModule;
                mmsi = parent.mmsi;
                utcEpoch = parent.utcEpoch;
                @display("p=280,85");
        }
        tracker: AisVesselTracker if enableTracker {
            @display("p=415,85");
        }
        app: <default("")> like IApp if hasApp {
            @display("p=550,85");
        }
        mac: AisMac {
            parameters:
                profile = parent.profile;
                utcEpoch = parent.utcEpoch;
                @display("p=415,235");
        }
        radio: AisRadioPort {
            parameters:
                mobilityModule = default("^.^.^.mobility");
                radioMediumModule = parent.radioMediumModule;
                carrierSense = parent.profile == "classBCs";
                @display("p=415,385");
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
