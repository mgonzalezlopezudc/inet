//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.examples.flexray;

import inet.linklayer.flexray.FlexRayClusterConfiguration;
import inet.node.flexray.FlexRayNode;
import inet.physicallayer.wired.common.WireJunction;
import inet.physicallayer.wired.flexray.FlexRayActiveStar;
import inet.physicallayer.wired.flexray.FlexRayWire;

network FlexRayCluster
{
    parameters:
        bool starOnA = default(false);
        bool dualChannel = default(false);
        @display("bgb=640,300");
    submodules:
        configuration: FlexRayClusterConfiguration {
            @display("p=75,45");
        }
        node[3]: FlexRayNode {
            configurationModule = "^.configuration";
            hasChannelB = parent.dualChannel;
            host.typename = "inet.applications.flexray.FlexRayDemoApp";
            @display("p=135,130,row,170;i=automotive/realistic/ecu");
        }
        tap[3]: WireJunction if !starOnA {
            @display("p=135,190,row,170");
        }
        starA: FlexRayActiveStar if starOnA {
            initiallyAsleep = true;
            @display("p=305,215");
        }
        starB: FlexRayActiveStar if dualChannel {
            initiallyAsleep = true;
            @display("p=305,65");
        }
    connections allowunconnected:
        for i = 0..2 {
            node[i].channelA <--> FlexRayWire <--> tap[i].port++ if !starOnA;
            node[i].channelA <--> FlexRayWire { delay = 75ns; } <--> starA.branch++ if starOnA;
            node[i].channelB <--> FlexRayWire { delay = 75ns; } <--> starB.branch++ if dualChannel;
        }
        for i = 0..1 {
            tap[i].port++ <--> FlexRayWire { delay = 125ns; } <--> tap[i+1].port++ if !starOnA;
        }
}
