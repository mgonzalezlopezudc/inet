// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.acousticfama;

import inet.applications.udpapp.UdpSink;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

// Records application message age at UDP reception, including queueing and medium access
// time.
//
simple MeasuredAcousticSink extends UdpSink
{
    parameters:
        @statistic[applicationDelay](source=messageAge(packetReceived); unit=s; record=vector; interpolationmode=none); // Message age at sink reception, including waiting and transmission time.
}

// Compares acoustic access policies with two sensors sending to one sink. The sink
// measures end-to-end delay for delivered packets.
//
network AcousticAccessComparison
{
    submodules:
        configurator: Ipv4NetworkConfigurator;
        radioMedium: AcousticRadioMedium;
        sensorA: StandardHost {
            @display("i=maritime/sensor");
        }
        sensorB: StandardHost {
            @display("i=maritime/sensor");
        }
        sink: StandardHost {
            @display("i=maritime/buoy");
        }
}
