//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its;

import inet.common.SimpleModule;

//
// ETSI TS 103 900 Release 2 Cooperative Awareness Basic Service (CA basic service).
//
// Periodically evaluates vehicle kinematics via ~ItsPosition and generates
// ~CamPacket messages over BTP-B (port 2001) and ~GeoNetworking Single-Hop
// Broadcast (SHB, 1 s lifetime). In vehicle mode (`roadsideUnit = false`),
// CAMs are triggered by heading (> 4 deg), position (> 4 m), or speed (> 0.5 m/s)
// changes relative to the last CAM whose PHY transmission actually started
// (tracked via ~CamTransmissionTag), bounded by `dccMinimumInterval` and a 1 s
// maximum interval. When `congestionSourceModule` is set, the effective channel
// busy ratio above 0.62 dynamically scales `dccMinimumInterval` toward 1 s.
// In RSU mode (`roadsideUnit = true`), CAMs are generated at the fixed
// `roadsideInterval`.
//
// @see ~CamPacket, ~CamTransmissionTag, ~ItsPosition, ~ItsG5Dcc, ~Btp, ~GeoNetworking
//
simple CamService extends SimpleModule
{
    parameters:
        bool generationEnabled = default(true); // Enables periodic CAM generation when true; incoming CAM reception remains active either way.
        int stationId = default(0); // Originating 32-bit ETSI ITS station identifier.
        bool roadsideUnit = default(false); // Selects fixed-rate RSU mode (station type 15) when true, or kinematic vehicle mode (station type 5) when false.
        string positionModule = default("^.position"); // Module path to ~ItsPosition providing coordinates, kinematics, and ITS timestamps.
        string radioModule = default("^.wlan.radio"); // Module path to the local radio monitored for `transmissionStarted` events of generated CAMs.
        string congestionSourceModule = default(""); // Optional ~ItsG5Dcc module path supplying `effectiveChannelBusyRatio` for vehicle CAM rate adaptation.
        int trafficClass = default(2); // GeoNetworking traffic class (0..3) assigned to outgoing CAMs.
        double checkInterval @unit(s) = default(100ms); // Periodic kinematic evaluation interval in `(0, 100ms]`.
        double dccMinimumInterval @unit(s) = default(100ms); // Baseline minimum CAM generation interval in `[100ms, 1s]`.
        double roadsideInterval @unit(s) = default(500ms); // Fixed CAM transmission interval in RSU mode (must be >= `500ms`).
        @class(CamService);
        @display("i=block/app");
        @signal[camPositionSampled](type=long); // TimestampIts in milliseconds from the position provider, before triggering a CAM.
        @signal[camGenerated](type=inet::Packet); // Emitted when a CAM is generated and submitted to BTP.
        @signal[camTransmitted](type=inet::Packet); // Emitted when a generated CAM begins PHY transmission on the radio.
        @signal[camReceived](type=inet::Packet); // Emitted when a valid incoming CAM is decoded from BTP-B.
        @statistic[camPositionSampled](record=vector?); // Position timestamps at generation checks, in milliseconds.
        @statistic[camGenerated](record=count); // Total number of CAMs generated and submitted.
        @statistic[camTransmitted](record=count); // Total number of generated CAMs whose PHY transmission started.
        @statistic[camReceived](record=count); // Total number of valid CAMs received from peer stations.
    gates:
        input lowerLayerIn; // Incoming CAM packets delivered by ~Btp on port 2001.
        output lowerLayerOut; // Outgoing CAM packets submitted to ~Btp on port 2001.
}
