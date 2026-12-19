// SPDX-License-Identifier: LGPL-3.0-or-later
package inet.showcases.maritimecapstone.delivery;

import inet.applications.maritimedtn.MarineDeliveryFeedback;
import inet.showcases.maritimecapstone.SmartOceanObservatory;

// Service links explicitly model reverse-path propagation. They do not model
// contention, radio reception, or battery consumption.
network FeedbackObservatory extends SmartOceanObservatory
{
    submodules:
        reportSource: MarineDeliveryFeedback {
            role = "origin";
            agentModule = "^.groundRelay.agent";
            gates: out[1];
        }
        reportBuoy: MarineDeliveryFeedback {
            role = "relay";
            gates: out[2];
        }
        reportSensor: MarineDeliveryFeedback { role = "endpoint"; sourceId = 42; }
        reportAuv: MarineDeliveryFeedback { role = "endpoint"; sourceId = 202; }
    connections allowunconnected:
        reportSource.out[0] --> { delay = 1ms; } --> reportBuoy.in;
        reportBuoy.out[0] --> { delay = 1ms; } --> reportSensor.in;
        reportBuoy.out[1] --> { delay = 200ms; } --> reportAuv.in;
}
