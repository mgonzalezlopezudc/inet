// SPDX-License-Identifier: LGPL-3.0-or-later

package inet.protocoltest.itsg5;

import inet.applications.its.DenmService;

simple ItsFacilitiesTestTransport
{
    @class(ItsFacilitiesTestTransport);
    gates:
        input in;
        output out;
}

module ItsDenmTestStation extends ItsFacilitiesTestStation
{
    parameters:
        btp.localPorts = [2001, 2002, 4000];
    submodules:
        denm: DenmService {
            stationId = parent.stationId;
            positionModule = "^.position";
        }
        transport: ItsFacilitiesTestTransport;
    connections allowunconnected:
        denm.lowerLayerOut --> btp.upperLayerIn++;
        denm.lowerLayerIn <-- btp.upperLayerOut++;
        transport.out --> btp.upperLayerIn++;
        transport.in <-- btp.upperLayerOut++;
}
