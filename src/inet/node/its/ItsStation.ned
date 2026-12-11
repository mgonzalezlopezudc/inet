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

// An unsigned ETSI ITS station with a single ITS-G5 interface.
module ItsStation
{
    parameters:
        int stationId = default(componentId()); // Override to use a fixed on-wire identifier.
        bool roadsideUnit = default(false);
        bool globalCongestionEnabled = default(true);
        bool camCongestionFeedbackEnabled = default(false);
        bool mapemEnabled = default(false);
        bool spatemEnabled = default(false);
        bool legacyGeoNetworking = default(false); // Profile 2 uses NON_NGV_10 for GN.
        bool captureEnabled = default(false);
        string coordinateSystemModule = default("^.^.coordinateSystem");
        string osgModel = default("");
        string osgModelColor = default("");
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
            localPorts = parent.mapemEnabled ? (parent.spatemEnabled ? [2001, 2002, 2003, 2004] : [2001, 2002, 2003]) :
                (parent.spatemEnabled ? [2001, 2002, 2004] : [2001, 2002]);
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
