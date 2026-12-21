import inet.applications.contract.IApp;
import inet.common.SimpleModule;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.mobility.static.StationaryMobility;
import inet.node.vdes.VdesShoreStation;
import inet.node.vdes.VdesVessel;
import inet.physicallayer.wireless.vdes.VdesRadio;
import inet.physicallayer.wireless.vdes.VdesRadioMedium;

simple VdeTerSocketProbe extends SimpleModule like IApp
{
    parameters:
        @class(::inet::vdes::test::VdeTerSocketProbe);
    gates:
        input socketIn;
        output socketOut;
}

simple VdeTerShortProbe
{
    parameters:
        string scenario;
        int variant = default(0);
        @class(::inet::vdes::test::VdeTerShortProbe);
    gates:
        output scriptedOut;
        output asmOut[2];
}

network VdeTerShortFixture
{
    parameters:
        bool racTierStimulus = default(false);
        **.terMac.reuseFreeDataForRac = false;
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem {
            sceneLatitude = 52deg;
            sceneLongitude = 4.5deg;
        }
        radioMedium: VdesRadioMedium;
        shore: VdesShoreStation {
            mmsi = 244000001;
            utcEpochSeconds = 946684800;
            enableTer = true;
            hasTerApp = true;
            terApp.typename = "VdeTerSocketProbe";
        }
        ship: VdesVessel {
            mmsi = 244001001;
            utcEpochSeconds = 946684800;
            enableTer = true;
            hasTerApp = true;
            terApp.typename = "VdeTerSocketProbe";
        }
        scriptedMobility: StationaryMobility {
            subjectModule = "";
        }
        scriptedRadio: VdesRadio {
            initialRadioMode = "transmitter";
            antenna.mobilityModule = "^.^.scriptedMobility";
            receiver.energyDetection = -109dBm;
            receiver.analogModel.defaultCenterFrequency = 157.2375MHz;
            receiver.analogModel.defaultBandwidth = 100kHz;
            receiver.analogModel.defaultSensitivity = -109dBm;
        }
        scriptedAis[2]: VdesVessel if racTierStimulus {
            mmsi = 244001099 + index;
            aisProfile = "scripted";
            mobility.initFromDisplayString = false;
            mobility.initialX = 100m;
            mobility.initialY = 0m;
            mobility.initialZ = 0m;
        }
        scriptedAsm[2]: VdesRadio if racTierStimulus {
            initialRadioMode = "transmitter";
            antenna.mobilityModule = "^.^.scriptedMobility";
            receiver.analogModel.defaultCenterFrequency = 161.95MHz + 50kHz * index;
            receiver.analogModel.defaultBandwidth = 16kHz;
            receiver.energyDetection = -109dBm;
            receiver.analogModel.defaultSensitivity = -109dBm;
        }
        probe: VdeTerShortProbe;
    connections allowunconnected:
        probe.scriptedOut --> scriptedRadio.upperLayerIn;
        for i=0..1 {
            probe.asmOut[i] --> scriptedAsm[i].upperLayerIn if racTierStimulus;
        }
}
