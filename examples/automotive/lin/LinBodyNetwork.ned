//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.examples.automotive.lin;

import inet.linklayer.lin.LinBus;
import inet.linklayer.lin.LinNode;
import inet.visualizer.contract.IAutomotiveBusVisualizer;

network LinBodyNetwork
{
    submodules:
        busVisualizer: <default("")> like IAutomotiveBusVisualizer if typename != "";
        master: LinBus {
            frameIds = [0x12, 0x23];
            dataLengths = [2, 4];
            @display("p=250,90;i=automotive/realistic/controller");
        }
        door: LinNode {
            frameId = 0x12;
            data = default([0x10, 0xF5]);
            @display("p=100,230;i=automotive/realistic/door");
        }
        mirror: LinNode {
            frameId = 0x23;
            data = default([0x4A, 0x55, 0x93, 0xE5]);
            @display("p=250,230;i=automotive/realistic/mirror");
        }
        monitor: LinNode {
            @display("p=400,230;i=automotive/realistic/monitor");
        }
    connections:
        master.port++ <--> door.bus;
        master.port++ <--> mirror.bus;
        master.port++ <--> monitor.bus;
}
