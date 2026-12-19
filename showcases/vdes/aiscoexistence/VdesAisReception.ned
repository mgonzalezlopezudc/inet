// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.vdes.aiscoexistence;

import inet.applications.ais.measurement.AisMeasurementObserver;
import inet.examples.vdes.VdesHarbor;
import inet.node.ais.AisVessel;

// Record AIS receptions at a vessel while it uses the other VDES services.
network VdesAisReception extends VdesHarbor
{
    parameters:
        bool hiddenPair = default(false); // Add a second Class A station with a synchronized entry stream.
    submodules:
        hidden: AisVessel if hiddenPair {
            mmsi = 244001901;
            @display("p=520,235;i=maritime/cargo");
        }
        measurement: AisMeasurementObserver {
            includeVdes = true;
            receivers = "ship[0]";
            trackingSources = "legacy";
            @display("p=485,35;is=s");
        }
}
