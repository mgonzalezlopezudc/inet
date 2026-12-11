// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.acousticfama;

import inet.applications.udpapp.UdpSink;
import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.acoustic.AcousticRadioMedium;

simple MeasuredAcousticSink extends UdpSink
{
    parameters:
        @statistic[applicationDelay](source=messageAge(packetReceived); unit=s; record=vector; interpolationmode=none);
}

network AcousticAccessComparison
{
    submodules:
        configurator: Ipv4NetworkConfigurator;
        radioMedium: AcousticRadioMedium;
        sensorA: StandardHost;
        sensorB: StandardHost;
        sink: StandardHost;
}
