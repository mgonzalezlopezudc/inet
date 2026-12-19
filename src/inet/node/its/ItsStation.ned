//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.node.its;

import inet.applications.its.CamService;
import inet.applications.its.DenmEventSource;
import inet.applications.its.DenmService;
import inet.applications.its.MapemService;
import inet.applications.its.SpatemService;
import inet.common.packet.recorder.PcapRecorder;
import inet.linklayer.ieee80211.ItsG5Interface;
import inet.mobility.contract.IMobility;
import inet.networklayer.common.InterfaceTable;
import inet.networklayer.geonetworking.GeoNetworking;
import inet.networklayer.geonetworking.ItsPosition;
import inet.transportlayer.btp.Btp;

//
// Unsigned ETSI ITS station with a single ITS-G5 wireless network interface.
//
// Composes an ~IMobility model, ~InterfaceTable, ~ItsPosition, ~ItsG5Interface
// (`wlan`), ~GeoNetworking (`router`), ~Btp (`btp`), and ETSI ITS facilities
// services (~CamService and ~DenmService, plus optional ~MapemService,
// ~SpatemService, ~DenmEventSource, and ~PcapRecorder).
//
// Can act as either a passenger vehicle (`roadsideUnit = false`, station type 5)
// or a stationary roadside unit (`roadsideUnit = true`, station type 15). By
// default, global congestion reporting between `wlan` and `router` is enabled,
// while CAM congestion-feedback rate control, MAPEM/SPATEM services, and PCAP
// capture are opt-in.
//
// @see ~ItsG5Interface, ~GeoNetworking, ~ItsPosition, ~Btp, ~CamService, ~DenmService, ~MapemService, ~SpatemService
//
module ItsStation
{
    parameters:
        int stationId = default(componentId()); // Originating 32-bit ITS station ID; override to assign a fixed on-wire identifier.
        bool roadsideUnit = default(false); // Configures RSU behavior (station type 15, non-mobile GN, and ~DenmEventSource) when true, or vehicle behavior when false.
        bool globalCongestionEnabled = default(true); // Enables ETSI TS 103 836-4-2 global CBR exchange between ~GeoNetworking and ~ItsG5Dcc.
        bool camCongestionFeedbackEnabled = default(false); // Feeds ~ItsG5Dcc effective CBR back to ~CamService to adapt the minimum CAM generation interval.
        bool mapemEnabled = default(false); // Instantiates ~MapemService and binds BTP port 2003 when true.
        bool spatemEnabled = default(false); // Instantiates ~SpatemService and binds BTP port 2004 when true.
        bool legacyGeoNetworking = default(false); // When true on profile 2, defaults outgoing GeoNetworking (EtherType `0x8947`) frames to `ITS_G5_NON_NGV_10`.
        bool captureEnabled = default(false); // Instantiates a ~PcapRecorder capturing IEEE 802.11 MAC frames on `wlan` when true.
        string coordinateSystemModule = default("^.^.coordinateSystem"); // Module path to the scene ~IGeographicCoordinateSystem passed to ~ItsPosition.
        string osgModel = default(""); // Optional 3D OSG model file path for visualization.
        string osgModelColor = default(""); // Optional color tint applied to the 3D OSG model.
        @networkNode;
        @display("i=device/car");
    submodules:
        mobility: <default("StationaryMobility")> like IMobility;
        interfaceTable: InterfaceTable;
        position: ItsPosition {
            mobilityModule = "^.mobility";
            coordinateSystemModule = parent.coordinateSystemModule;
        }
        wlan: ItsG5Interface {
            interfaceTableModule = absPath("^.interfaceTable");
            radio.antenna.mobilityModule = "^.^.^.mobility";
            llc.legacyEtherType = parent.legacyGeoNetworking && this.profile == 2 ? 0x8947 : -1;
            dcc.globalBusyRatioModule = parent.globalCongestionEnabled ? "^.^.router" : "";
        }
        router: GeoNetworking {
            positionModule = "^.position";
            interfaceModule = "^.wlan";
            mobile = !parent.roadsideUnit;
            stationType = parent.roadsideUnit ? 15 : 5;
            congestionEnabled = default(parent.globalCongestionEnabled);
            radioModule = parent.globalCongestionEnabled ? "^.wlan.radio" : "";
            localBusyRatioModule = parent.globalCongestionEnabled ?
                (parent.wlan.profile == 1 ? "^.wlan.localBusyRatio" : "^.wlan.radioEnvironmentMeasurement") : "";
        }
        btp: Btp {
            localPorts = default(parent.mapemEnabled ? (parent.spatemEnabled ? [2001, 2002, 2003, 2004] : [2001, 2002, 2003]) :
                (parent.spatemEnabled ? [2001, 2002, 2004] : [2001, 2002]));
        }
        cam: CamService {
            stationId = parent.stationId;
            roadsideUnit = parent.roadsideUnit;
            positionModule = "^.position";
            radioModule = "^.wlan.radio";
            congestionSourceModule = parent.camCongestionFeedbackEnabled && parent.wlan.dccEnabled ? "^.wlan.dcc" : "";
        }
        denm: DenmService {
            stationId = parent.stationId;
            roadsideUnit = parent.roadsideUnit;
            positionModule = "^.position";
        }
        mapem: MapemService if mapemEnabled {
            stationId = parent.stationId;
        }
        spatem: SpatemService if spatemEnabled {
            stationId = parent.stationId;
        }
        eventSource: DenmEventSource if roadsideUnit {
            denmModule = "^.denm";
        }
        pcapRecorder: PcapRecorder if captureEnabled {
            moduleNamePatterns = "wlan";
            receivingSignalNames = "";
            dumpProtocols = "ieee80211mac";
            verbose = false;
        }
    connections allowunconnected:
        cam.lowerLayerOut --> btp.upperLayerIn++;
        cam.lowerLayerIn <-- btp.upperLayerOut++;
        denm.lowerLayerOut --> btp.upperLayerIn++;
        denm.lowerLayerIn <-- btp.upperLayerOut++;
        mapem.lowerLayerOut --> btp.upperLayerIn++ if mapemEnabled;
        mapem.lowerLayerIn <-- btp.upperLayerOut++ if mapemEnabled;
        spatem.lowerLayerOut --> btp.upperLayerIn++ if spatemEnabled;
        spatem.lowerLayerIn <-- btp.upperLayerOut++ if spatemEnabled;
        btp.lowerLayerOut --> router.upperLayerIn;
        router.upperLayerOut --> btp.lowerLayerIn;
        router.lowerLayerOut --> wlan.upperLayerIn;
        wlan.upperLayerOut --> router.lowerLayerIn;
}
