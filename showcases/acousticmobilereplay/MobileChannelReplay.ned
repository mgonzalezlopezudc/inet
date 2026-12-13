// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.acousticmobilereplay;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.common.contract.packetlevel.IRadioMedium;

// Replays the acoustic link between a moving surveyor and a logger using endpoint tracks
// and path snapshots from the same dataset.
//
network MobileChannelReplay
{
    submodules:
        configurator: Ipv4NetworkConfigurator;
        radioMedium: <> like IRadioMedium;
        surveyor: StandardHost {
            @display("i=maritime/auv");
        }
        logger: StandardHost {
            @display("i=maritime/sensor");
        }
}
