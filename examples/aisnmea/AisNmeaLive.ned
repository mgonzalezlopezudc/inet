package inet.examples.aisnmea;

import inet.applications.ais.AisNmeaRecorder;
import inet.applications.aisnmealive.AisNmeaUdpApp;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.emulation.transportlayer.udp.ExtLowerUdp;
import inet.node.ais.AisShoreStation;
import inet.node.ais.AisVessel;
import inet.physicallayer.wireless.ais.AisRadioMedium;

// Exports reports from the simulated harbor as NMEA sentences over loopback UDP during a
// real-time run.
//
network AisNmeaLive
{
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem;
        radioMedium: AisRadioMedium;
        shore: AisShoreStation {
            mmsi = 1234500;
            @display("i=maritime/coaststation");
        }
        ship: AisVessel {
            mmsi = 244001001;
            @display("i=maritime/cargo");
        }
        recorder: AisNmeaRecorder {
            stationModule = "^.ship";
            recordOwnReports = false;
        }
        app: AisNmeaUdpApp {
            recorderModule = "^.recorder";
        }
        udp: ExtLowerUdp;
    connections allowunconnected:
        app.socketOut --> udp.appIn;
        udp.appOut --> app.socketIn;
}
