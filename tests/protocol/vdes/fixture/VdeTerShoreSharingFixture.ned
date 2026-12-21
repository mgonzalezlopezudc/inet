import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.mobility.static.StationaryMobility;
import inet.node.vdes.VdesShoreStation;
import inet.node.vdes.VdesVessel;
import inet.physicallayer.wireless.vdes.VdesRadio;
import inet.physicallayer.wireless.vdes.VdesRadioMedium;

simple VdeTerShoreSharingProbe
{
    parameters:
        bool expire;
        int handoffCase;
        @class(::inet::vdes::test::VdeTerShoreSharingProbe);
    gates:
        output scriptedOut;
}

network VdeTerShoreSharingFixture
{
    parameters:
        bool expire = default(false);
        int handoffCase = default(0);
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem {
            sceneLatitude = 52deg;
            sceneLongitude = 4.5deg;
        }
        radioMedium: VdesRadioMedium;
        shore[2]: VdesShoreStation {
            mmsi = 244000001 + index;
            utcEpochSeconds = 946684800;
            enableTer = true;
            hasTerApp = true;
            terApp.typename = "VdeTerSocketProbe";
            terMac.controllerId = index + 1;
            terMac.bulletinPriority = 1 - index;
            terMac.bulletinFrameOffset = index * 3;
            terMac.bulletinLifetimeMinutes = index == 0 && parent.expire ? 1 : 3;
            terMac.bulletinWest = index == 0 ? -108000 : 2698;
            terMac.bulletinEast = index == 0 ? 2702 : 108000;
            terMac.firstAscPosition = index == 0 ? 9 : 12;
            terMac.lastAscPosition = index == 0 ? 11 : 14;
            terMac.firstAllocationLane = index == 0 ? 1 : 3;
            terMac.uplinkLanes = index == 0 ? 2 : 5;
            mobility.initialX = index == 0 ? -800m : 800m;
            mobility.initialY = 0m;
            mobility.initialZ = 0m;
        }
        vessel[2]: VdesVessel {
            mmsi = 244001001 + index;
            utcEpochSeconds = 946684800;
            aisProfile = "scripted";
            enableTer = true;
            hasTerApp = true;
            terApp.typename = "VdeTerSocketProbe";
            mobility.typename = "VdesSatelliteTrajectory";
        }
        probe: VdeTerShoreSharingProbe {
            expire = parent.expire;
            handoffCase = parent.handoffCase;
        }
        scriptedMobility: StationaryMobility if handoffCase != 0 {
            subjectModule = "";
            initFromDisplayString = false;
            initialX = 400m;
            initialY = 0m;
            initialZ = 0m;
        }
        scriptedRadio: VdesRadio if handoffCase != 0 {
            initialRadioMode = "transmitter";
            antenna.mobilityModule = "^.^.scriptedMobility";
            receiver.analogModel.defaultCenterFrequency = 157.2375MHz;
            receiver.analogModel.defaultBandwidth = 100kHz;
            receiver.energyDetection = -109dBm;
            receiver.analogModel.defaultSensitivity = -109dBm;
        }
    connections allowunconnected:
        probe.scriptedOut --> scriptedRadio.upperLayerIn if handoffCase != 0;
}
