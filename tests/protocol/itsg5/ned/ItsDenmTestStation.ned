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

simple ItsFacilitiesDeliveryProbe
{
    @class(ItsFacilitiesDeliveryProbe);
    @signal[packetSentToUpper](type=inet::Packet);
    gates:
        input lowerIn;
        output upperOut;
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
        denmProbe: ItsFacilitiesDeliveryProbe;
    connections allowunconnected:
        denm.lowerLayerOut --> btp.upperLayerIn++;
        denm.lowerLayerIn <-- denmProbe.upperOut;
        denmProbe.lowerIn <-- btp.upperLayerOut++;
        transport.out --> btp.upperLayerIn++;
        transport.in <-- btp.upperLayerOut++;
}
