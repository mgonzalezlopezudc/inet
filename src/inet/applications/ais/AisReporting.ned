// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.applications.ais;

import inet.common.SimpleModule;

// Builds AIS reports from vessel identity and current motion. The geographic coordinate
// system converts scene coordinates to AIS positions. The module also publishes decoded
// reports for local listeners such as AisVesselTracker.
//
simple AisReporting extends SimpleModule
{
    parameters:
        string mobilityModule; // Path to the mobility model providing position and orientation.
        string geographicCoordinateSystemModule; // Path to the coordinate system mapping scene positions to geographic coordinates.
        int mmsi; // Maritime Mobile Service Identity. Assign a unique value to each station.
        string vesselName @mutable = default(""); // Name carried in the vessel's static reports.
        string callSign @mutable = default(""); // Radio call sign advertised in static data.
        string destination @mutable = default(""); // Voyage destination text carried in the voyage report.
        int shipType @mutable = default(0); // Encoded AIS ship and cargo type.
        int navigationStatus @mutable = default(15); // Encoded AIS navigational status. Code 15 denotes undefined status.
        int rateOfTurn @mutable = default(-128); // Encoded Annex 7 rate of turn, -128 means unavailable.
        int dimensions @mutable = default(0); // Packed Annex 7 reference point, Figure 38.
        int positionFixingDevice @mutable = default(0); // AIS code for the positioning device. Zero indicates an unspecified device.
        int manufacturerId = default(0); // Packed 42-bit manufacturer identifier from Annex 7 Table 78.
        double utcEpoch @unit(s) = default(0s); // Unix time at simulation time zero.
        @class(ais::AisReporting);
        @display("i=maritime/ais_transponder");
        @signal[reportReceived](type=inet::Packet); // Decoded AIS report delivered to the local reporting module.
        @signal[staticDataChanged](type=long); // A change to the station's advertised static data.
        @statistic[reportsReceived](source=reportReceived; record=count); // Number of reports decoded locally, including repeat observations of a vessel.
    gates:
        input receiveIn; // Decoded reports from the station's AIS MAC.
}
