// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.node.ais;

import inet.applications.ais.AisReporting;
import inet.applications.ais.AisVesselTracker;
import inet.applications.contract.IApp;
import inet.common.lifecycle.NodeStatus;
import inet.linklayer.ais.AisMac;
import inet.mobility.static.StationaryMobility;
import inet.physicallayer.wireless.ais.AisRadioPort;

// Models a stationary AIS shore station with a reporting module, MAC and two receive
// channels. Configure a unique MMSI and coordinate fixed slots across shore stations.
// The tracker and application are optional.
//
module AisBaseStation
{
    parameters:
        int mmsi; // Maritime Mobile Service Identity. Assign a unique value to each station.
        bool enableTracker = default(false); // Add a local tracker for reports decoded by this station.
        bool hasApp = default(false); // Instantiate the optional application. Configure app.typename when enabled.
        string radioMediumModule = default("^.^.^.radioMedium"); // Path to the shared medium as resolved by the radio.
        string geographicCoordinateSystemModule = default("^.^.geographicCoordinateSystem"); // Path to the coordinate system mapping scene positions to geographic coordinates.
        double utcEpoch @unit(s) = default(0s); // Unix time at simulation time zero, in seconds.
        @networkNode;
        @display("i=device/antennatower");
    submodules:
        status: NodeStatus;
        mobility: StationaryMobility;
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
                profile = "shore";
                utcEpoch = parent.utcEpoch;
        }
        radio: AisRadioPort {
            parameters:
                mobilityModule = default("^.^.^.mobility");
                radioMediumModule = parent.radioMediumModule;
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
