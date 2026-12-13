// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.acousticnetwork;

import inet.linklayer.acking.AckingMac;
import inet.linklayer.csmaca.CsmaCaMac;

// The statistic measures age of the application payload at radio handoff.
module MeasuredAckingMac extends AckingMac
{
    parameters:
        @statistic[accessWait](title="application generation to MAC departure"; source="dataAge(packetSentToLower)"; record=vector; unit=s; interpolationmode=none); // Time from application generation until the MAC submits the packet to the radio.
}

// Records application payload age when a frame leaves the MAC for the radio.
//
module MeasuredCsmaCaMac extends CsmaCaMac
{
    parameters:
        @statistic[accessWait](title="application generation to MAC departure"; source="dataAge(packetSentToLower)"; record=vector; unit=s; interpolationmode=none); // Time from application generation until the MAC submits the packet to the radio.
}
