// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.showcases.acousticmobilereplay;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.node.inet.StandardHost;
import inet.physicallayer.wireless.common.contract.packetlevel.IRadioMedium;

network MobileChannelReplay
{
    submodules:
        configurator: Ipv4NetworkConfigurator;
        radioMedium: <> like IRadioMedium;
        surveyor: StandardHost;
        logger: StandardHost;
}
