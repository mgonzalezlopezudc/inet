package inet.applications.aisnmealive;

import inet.common.SimpleModule;

// Sends one UDP datagram per NMEA sentence emitted by AisNmeaRecorder to the IPv4
// loopback address. A multipart report spans several datagrams. Use RealTimeScheduler
// and nanosecond or finer simulation resolution.
//
simple AisNmeaUdpApp extends SimpleModule
{
    parameters:
        string recorderModule = default(""); // Path to the AisNmeaRecorder emitting sentenceEncoded.
        int localPort = default(0); // Local UDP port to bind.
        int destinationPort = default(0); // UDP port of the loopback sentence consumer.
        double stopTime @unit(s) = default(0s); // Exclusive end of sentence export. Must precede the simulation time limit.
        @class(AisNmeaUdpApp);
        @display("i=maritime/nmea_stream");
    gates:
        input socketIn; // Incoming UDP data and service indications.
        output socketOut; // Data and control requests to the UDP service.
}
