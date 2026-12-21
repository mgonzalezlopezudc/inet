package inet.examples.aisnmea;

import inet.applications.ais.AisNmeaRecorder;
import inet.applications.ais.measurement.AisMeasurementObserver;
import inet.applications.aisnmealive.AisNmeaUdpApp;
import inet.common.geometry.common.Wgs84AnchoredGeographicCoordinateSystem;
import inet.emulation.transportlayer.udp.ExtLowerUdp;
import inet.node.ais.AisShoreStation;
import inet.node.ais.AisVessel;
import inet.physicallayer.wireless.ais.AisRadioMedium;

// Pairs NMEA export with AIS measurements so a multipart report can be matched to the
// sentences received over UDP.
//
network AisNmeaMultipart
{
    submodules:
        geographicCoordinateSystem: Wgs84AnchoredGeographicCoordinateSystem;
        radioMedium: AisRadioMedium;
        shore: AisShoreStation {
            mmsi = 1234500;
            @display("i=maritime/coaststation");
        }
        ship[3]: AisVessel {
            mmsi = 244001001 + index;
            @display("i=maritime/cargo");
        }
        recorder: AisNmeaRecorder {
            stationModule = "^.ship[0]";
            recordOwnReports = false;
        }
        measurement: AisMeasurementObserver;
        app: AisNmeaUdpApp {
            recorderModule = "^.recorder";
        }
        udp: ExtLowerUdp;
    connections allowunconnected:
        app.socketOut --> udp.appIn;
        udp.appOut --> app.socketIn;
}
