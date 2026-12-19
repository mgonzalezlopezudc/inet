//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.examples.automotive.lin;

import inet.common.scenario.ScenarioManager;
import inet.linklayer.lin.LinBus;
import inet.linklayer.lin.LinNode;

network LinScheduledNetwork
{
    submodules:
        scenarioManager: ScenarioManager;
        master: LinBus {
            @display("i=automotive/realistic/controller");
        }
        leftDoor: LinNode {
            @display("i=automotive/realistic/door");
            frameId = 0x12;
            eventId = 0x20;
            data = [0, 0x10];
        }
        rightDoor: LinNode {
            @display("i=automotive/realistic/door");
            frameId = 0x23;
            eventId = 0x20;
            data = [0, 0x20];
        }
        lamp: LinNode {
            @display("i=automotive/realistic/lamp");
            frameId = 7;
            data = [1];
            classicChecksum = true;
        }
        monitor: LinNode {
            @display("i=automotive/realistic/monitor");
        }
    connections:
        master.port++ <--> leftDoor.bus;
        master.port++ <--> rightDoor.bus;
        master.port++ <--> lamp.bus;
        master.port++ <--> monitor.bus;
}
