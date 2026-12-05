//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_GEONETWORKINGTESTSUPPORT_H
#define __INET_GEONETWORKINGTESTSUPPORT_H

#include "ProtocolTest.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/geonetworking/GeoNetworkingReq_m.h"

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
