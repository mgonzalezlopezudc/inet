//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.applications.its;

import inet.common.SimpleModule;

//
// ETSI TS 103 831 Release 2 Decentralized Environmental Notification Basic Service.
//
// Manages the lifecycle of ~DenmPacket hazard notifications over BTP-B (port 2002)
// and ~GeoNetworking GeoBroadcast. Supports programmatic event origination,
// updates, and cancellations (e.g., driven by ~DenmEventSource), scheduled
// repetitions, validity expiration tracking, and duplicate/obsolete filtering
// of incoming DENM actions.
//
// @see ~DenmEventSource, ~DenmPacket, ~ItsPosition, ~Btp, ~GeoNetworking
//
simple DenmService extends SimpleModule
{
    parameters:
        int stationId = default(0); // Originating 32-bit ETSI ITS station identifier.
        bool roadsideUnit = default(false); // Sets originating station type to RSU (15) when true or vehicle (5) when false.
        string positionModule = default("^.position"); // Module path to ~ItsPosition providing ITS timestamps.
        int trafficClass = default(0); // GeoNetworking traffic class (0..3) assigned to outgoing DENMs.
        @class(DenmService);
        @display("i=block/app");
        @signal[denmSubmitted](type=inet::Packet); // Emitted whenever an originated, updated, repeated, or cancelled DENM is submitted to BTP.
        @signal[denmReceived](type=inet::Packet); // Emitted when a non-duplicate, valid incoming DENM is accepted.
        @signal[denmExpired](type=long); // Expired sequence number, with full action ID in DenmService::Expiration details.
        @statistic[denmSubmitted](record=count); // Total number of DENM packets submitted to BTP.
        @statistic[denmReceived](record=count); // Total number of valid, non-duplicate DENMs received.
        @statistic[denmExpired](record=count); // Total number of expired received DENM entries.
    gates:
        input lowerLayerIn; // Incoming DENM packets delivered by ~Btp on port 2002.
        output lowerLayerOut; // Outgoing DENM packets submitted to ~Btp on port 2002.
}
