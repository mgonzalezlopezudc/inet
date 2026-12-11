//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_GEONETWORKINGTESTSUPPORT_H
#define __INET_GEONETWORKINGTESTSUPPORT_H

#include "ProtocolTest.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/geonetworking/GeoNetworkingReq_m.h"
#include "inet/transportlayer/contract/btp/BtpPortTag_m.h"

namespace inet::protocoltest {

class GeoNetworkingTestEndpoint : public cSimpleModule
{
  protected:
    virtual void handleMessage(cMessage *message) override
    {
        emit(packetReceivedFromLowerSignal, message);
        delete message;
    }

  public:
    void submitTransport(bool interactive, uint16_t destination)
    {
        auto packet = new Packet("btpPayload", makeShared<BytesChunk>(std::vector<uint8_t>{1, 2, 3}));
        auto request = packet->addTag<BtpReq>();
        request->setInteractive(interactive);
        request->setDestinationPort(destination);
        if (interactive)
            request->setSourcePort(4001);
        else
            request->setDestinationPortInfo(0x1234);
        packet->addTag<GeoNetworkingReq>()->setTrafficClass(2);
        send(packet, "out");
    }

    void submit(uint8_t identifier, int trafficClass, const std::function<void(GeoNetworkingReq&)>& configure = {})
    {
        auto packet = new Packet("testPayload", makeShared<BytesChunk>(std::vector<uint8_t>{identifier, 2, 3}));
        auto request = packet->addTag<GeoNetworkingReq>();
        request->setTrafficClass(trafficClass);
        request->setNextHeader(GEO_NETWORKING_BTP_B);
        request->setLifetime(SimTime(1));
        if (configure)
            configure(*request);
        send(packet, "out");
    }
};

Define_Module(GeoNetworkingTestEndpoint);

} // namespace inet::protocoltest

#endif
