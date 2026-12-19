//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.examples.automotive.ecu;

import inet.applications.automotive.gateway.AutomotiveEcu;
import inet.common.scenario.ScenarioManager;
import inet.queueing.sink.PassivePacketSink;
import inet.queueing.source.ActivePacketSource;

// A foreground control input interrupts computation on the same ECU.
// The optional background source substitutes a packet for the periodic timer.
network EcuScheduling
{
    parameters:
        bool packetBackground = default(false);
    submodules:
        scenarioManager: ScenarioManager;
        source: ActivePacketSource {
            packetRepresentation = "bytes";
            packetLength = 8B;
            packetData = 170;
        }
        background: ActivePacketSource if packetBackground {
            packetLength = 2B;
            initialProductionOffset = 1ms;
            productionInterval = 100ms;
        }
        ecu: AutomotiveEcu {
            @display("i=automotive/realistic/ecu");
        }
        sink: PassivePacketSink;
    connections:
        source.out --> ecu.in;
        background.out --> ecu.backgroundIn if packetBackground;
        ecu.out --> sink.in;
}
