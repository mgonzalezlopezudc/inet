//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_PROTOCOLTEST_OCBTESTSUPPORT_H
#define __INET_PROTOCOLTEST_OCBTESTSUPPORT_H

#include "ProtocolTest.h"
#include "inet/common/IProtocolRegistrationListener.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/Simsignals.h"
#include "inet/common/checksum/Checksum.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/linklayer/common/MacAddressTag_m.h"
#include "inet/linklayer/common/UserPriorityTag_m.h"
#include "inet/linklayer/ieee80211/mac/Ieee80211Frame_m.h"
#include "inet/networklayer/ipv4/Ipv4Header_m.h"
#include "inet/networklayer/ipv4/Ipv4HeaderSerializer.h"
#include "inet/physicallayer/wireless/ieee80211/packetlevel/Ieee80211Radio.h"

namespace inet::protocoltest {

using namespace ieee80211;
using namespace physicallayer;

inline const MacAddress senderAddress("02-00-00-00-00-01");
inline const MacAddress receiverAddress("02-00-00-00-00-02");
inline const MacAddress peerAddress("02-00-00-00-00-03");

class OcbTestEndpoint : public cSimpleModule
{
  protected:
    void initialize() override
    {
        registerProtocol(Protocol::ipv4, gate("out"), gate("in"));
    }

    void handleMessage(cMessage *message) override
    {
        auto packet = check_and_cast<Packet *>(message);
        emit(packetReceivedFromLowerSignal, packet);
        delete packet;
    }

  public:
    void sendPayload(uint8_t id, const MacAddress& destination, int priority = -1, size_t length = 100,
            const std::function<void(Packet *)>& configure = {})
    {
        auto packet = new Packet("testPayload", makeShared<BytesChunk>(std::vector<uint8_t>(length, id)));
        auto ipv4 = makeShared<Ipv4Header>();
        ipv4->setTotalLengthField(IPv4_MIN_HEADER_LENGTH + B(length));
        ipv4->setProtocolId(static_cast<IpProtocolId>(253)); // Experimental IP protocol number.
        ipv4->setChecksumMode(CHECKSUM_COMPUTED);
        ipv4->setChecksum(0);
        MemoryOutputStream headerBytes;
        Ipv4HeaderSerializer::serialize(headerBytes, *ipv4);
        ipv4->setChecksum(internetChecksum(headerBytes.getData()));
        packet->insertAtFront(ipv4);
        packet->addTag<PacketProtocolTag>()->setProtocol(&Protocol::ipv4);
        packet->addTag<MacAddressReq>()->setDestAddress(destination);
        if (priority >= 0)
            packet->addTag<UserPriorityReq>()->setUserPriority(priority);
        if (configure)
            configure(packet);
        send(packet, "out");
    }
};

Define_Module(OcbTestEndpoint);

inline Action sendPayloadAt(double time, uint8_t id, const MacAddress& destination, int priority = -1, size_t length = 100)
{
    return action().at(time).run<OcbTestEndpoint>("sender.endpoint", [=](OcbTestEndpoint& endpoint) {
        endpoint.sendPayload(id, destination, priority, length);
    });
}

inline bool hasPayload(const PacketEvent& event, uint8_t id, const MacAddress& destination, int priority = -1)
{
    const auto packet = event.packet;
    const auto addresses = packet->getTag<MacAddressInd>();
    const auto up = packet->findTag<UserPriorityInd>();
    auto bytes = packet->peekDataAt<BytesChunk>(IPv4_MIN_HEADER_LENGTH)->getBytes();
    return bytes == std::vector<uint8_t>(100, id) &&
           packet->getTag<PacketProtocolTag>()->getProtocol() == &Protocol::ipv4 &&
           addresses->getSrcAddress() == senderAddress && addresses->getDestAddress() == destination &&
           (priority < 0 ? !up : up && up->getUserPriority() == priority);
}

inline bool isDataFrame(const MatchContext& context)
{
    return context.event.packet &&
        dynamicPtrCast<const Ieee80211DataHeader>(context.event.packet->peekAtFront<Chunk>()) != nullptr;
}

inline bool isAckFrame(const MatchContext& context)
{
    return context.event.packet &&
        dynamicPtrCast<const Ieee80211AckFrame>(context.event.packet->peekAtFront<Chunk>()) != nullptr;
}

inline void mutateDataHeader(Packet *packet, const std::function<void(Ieee80211DataHeader&)>& mutate)
{
    auto phy = Ieee80211Radio::peekIeee80211PhyHeaderAtFront(packet);
    auto prefix = packet->popAtFront<Chunk>(phy->getChunkLength());
    auto header = packet->removeAtFront<Ieee80211DataHeader>();
    mutate(*header);
    packet->insertAtFront(header);
    packet->insertAtFront(prefix);
}

} // namespace inet::protocoltest

#endif
