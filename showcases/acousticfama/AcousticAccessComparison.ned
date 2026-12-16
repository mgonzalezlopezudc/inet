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
    parameters:
        @display("bgb=620,360");
        @figure[sky](type=rectangle; pos=0,0; size=620,88; fillColor=#eaf4fb; lineOpacity=0; zIndex=-3);
        @figure[waterUpper](type=rectangle; pos=0,88; size=620,122; fillColor=#bfe3f6; lineOpacity=0; zIndex=-3);
        @figure[waterLower](type=rectangle; pos=0,210; size=620,115; fillColor=#8ac5e6; lineOpacity=0; zIndex=-3);
        @figure[seabed](type=rectangle; pos=0,325; size=620,35; fillColor=#5c9ec7; lineOpacity=0; zIndex=-3);
        @figure[surfaceLine](type=line; points=0,88,620,88; lineColor=#2b7ab0; lineWidth=2; zIndex=-2);
        @figure[pathA](type=line; points=130,290,310,96; lineColor=#2856a1; lineStyle=dashed; lineWidth=1.5; zIndex=-2);
        @figure[pathB](type=line; points=490,290,310,96; lineColor=#2856a1; lineStyle=dashed; lineWidth=1.5; zIndex=-2);
        @figure[peerPath](type=line; points=155,295,465,295; lineColor=#0e455f; lineStyle=dotted; lineWidth=1.5; zIndex=-2);
        @figure[peerLabel](type=text; pos=310,302; anchor=n; text="300 m peer separation (200 ms)"; color=#0e455f; zIndex=-1);
        *.mobility.updateDisplayString = false;
    submodules:
        configurator: Ipv4NetworkConfigurator {
            @display("p=75,44;is=s");
        }
        radioMedium: AcousticRadioMedium {
            @display("p=545,44;is=s");
        }
        sensorA: StandardHost {
            @display("p=130,290;i=maritime/sensor");
        }
        sensorB: StandardHost {
            @display("p=490,290;i=maritime/sensor");
        }
        sink: StandardHost {
            @display("p=310,88;i=maritime/buoy");
        }
}
