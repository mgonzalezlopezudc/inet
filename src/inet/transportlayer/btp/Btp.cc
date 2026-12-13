//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include <algorithm>
#include <map>

#include "inet/common/ProtocolGroup.h"
#include "inet/common/ProtocolTag_m.h"
#include "inet/common/SimpleModule.h"
#include "inet/common/Simsignals.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/socket/SocketTag_m.h"
#include "inet/networklayer/geonetworking/GeoNetworkingReq_m.h"
#include "inet/transportlayer/btp/BtpHeader_m.h"
#include "inet/transportlayer/contract/btp/BtpPortTag_m.h"
#include "inet/transportlayer/contract/btp/BtpProtocol.h"
#include "inet/transportlayer/contract/btp/IBtpSocketService.h"
#include "inet/transportlayer/contract/btp/BtpSocket.h"

namespace inet {

/**
 * ETSI Basic Transport Protocol (BTP-A and BTP-B) simple module implementation.
 *
 * Maps configured local BTP ports to upper-layer facilities gate pairs, tracks
 * bound BtpSocket identities, encapsulates/decapsulates BtpAHeader and BtpBHeader
 * chunks, and relays packets between facilities services and GeoNetworking.
 */
class Btp : public SimpleModule, public IBtpSocketService
{
  protected:
    std::map<uint16_t, int> bindings; ///< Map from configured local BTP port to upper-layer gate index.
    std::map<int, int> socketIds; ///< Map from upper-layer gate index to bound socket ID (-1 when unbound).

    /**
     * Validates and builds the configured local-port-to-gate bindings.
     */
    virtual void initialize() override;

    /**
     * Routes incoming packets from lower or upper gates to delivery or submission handling.
     *
     * @param message Incoming packet message.
     */
    virtual void handleMessage(cMessage *message) override;

    /**
     * Encapsulates an upper-layer packet with a BTP-A or BTP-B header and sends it to GeoNetworking.
     *
     * @param packet Outgoing facilities packet tagged with @c BtpReq.
     */
    void submit(Packet *packet);

    /**
     * Decapsulates a BTP header from an incoming GeoNetworking packet and delivers it to the bound port gate.
     *
     * @param packet Incoming packet from GeoNetworking.
     */
    void deliver(Packet *packet);

    /**
     * Emits @c packetDroppedSignal with the given reason and deletes the packet.
     *
     * @param packet Dropped packet.
     * @param reason Drop reason code.
     */
    void drop(Packet *packet, PacketDropReason reason);

  public:
    /**
     * Associates a BtpSocket ID with the configured local BTP port and upper-layer gate.
     *
     * @param inputGate Gate on this BTP module receiving packets from the socket's output gate.
     * @param port Configured local BTP port number.
     * @param socketId Unique socket identifier to bind.
     */
    void bindSocket(cGate *inputGate, int port, int socketId) override;

    /**
     * Unbinds a BtpSocket ID from its upper-layer gate.
     *
     * @param inputGate Gate on this BTP module associated with the socket.
     * @param socketId Socket identifier to unbind.
     */
    void closeSocket(cGate *inputGate, int socketId) override;
};

Define_Module(Btp);

void Btp::initialize()
{
    SimpleModule::initialize();
    const auto ports = check_and_cast<const cValueArray *>(par("localPorts").objectValue());
    if (ports->size() != gateSize("upperLayerIn") || ports->size() != gateSize("upperLayerOut"))
        throw cRuntimeError("BTP requires a port binding for each pair of facilities gates");
    for (int i = 0; i < ports->size(); ++i) {
        const auto port = ports->get(i).intValue();
        if (port <= 0 || port > UINT16_MAX || !bindings.emplace(port, i).second)
            throw cRuntimeError("Invalid or duplicate BTP local port %" PRId64, static_cast<int64_t>(port));
    }
    WATCH_MAP(bindings);
    WATCH_EXPR("numBoundSockets", std::count_if(socketIds.begin(), socketIds.end(),
            [](const auto& entry) { return entry.second != -1; }));
}

void Btp::handleMessage(cMessage *message)
{
    auto packet = check_and_cast<Packet *>(message);
    if (packet->arrivedOn("lowerLayerIn"))
        deliver(packet);
    else
        submit(packet);
}

void Btp::bindSocket(cGate *inputGate, int port, int socketId)
{
    Enter_Method("bind BTP socket");
    const auto binding = bindings.find(port);
    const auto existing = inputGate ? socketIds.find(inputGate->getIndex()) : socketIds.end();
    if (!inputGate || inputGate->getOwnerModule() != this || inputGate->getBaseName() != std::string("upperLayerIn") ||
        binding == bindings.end() || binding->second != inputGate->getIndex() ||
        (existing != socketIds.end() && existing->second != -1))
        throw cRuntimeError("BTP socket port does not match an available configured gate");
    socketIds[binding->second] = socketId;
}

void Btp::closeSocket(cGate *inputGate, int socketId)
{
    Enter_Method("close BTP socket");
    const auto found = socketIds.find(inputGate->getIndex());
    if (found != socketIds.end() && found->second == socketId)
        found->second = -1;
}

void Btp::submit(Packet *packet)
{
    const auto socket = packet->removeTagIfPresent<SocketReq>();
    if (socket) {
        const auto bound = socketIds.find(packet->getArrivalGate()->getIndex());
        if (bound == socketIds.end() || bound->second != socket->getSocketId()) {
            drop(packet, NO_PROTOCOL_FOUND);
            return;
        }
    }
    packet->removeTagIfPresent<SocketInd>();
    packet->removeTagIfPresent<BtpInd>();
    const auto request = packet->removeTagIfPresent<BtpReq>();
    if (!request || request->getDestinationPort() == 0) {
        drop(packet, NO_PROTOCOL_FOUND);
        return;
    }
    const auto networkRequest = packet->addTagIfAbsent<GeoNetworkingReq>();
    if (request->getInteractive()) {
        auto header = makeShared<BtpAHeader>();
        header->setDestinationPort(request->getDestinationPort());
        header->setSourcePort(request->getSourcePort());
        packet->insertAtFront(header);
        networkRequest->setNextHeader(GEO_NETWORKING_BTP_A);
        packet->addTagIfAbsent<PacketProtocolTag>()->setProtocol(&BtpProtocol::btpA);
    }
    else {
        auto header = makeShared<BtpBHeader>();
        header->setDestinationPort(request->getDestinationPort());
        header->setDestinationPortInfo(request->getDestinationPortInfo());
        packet->insertAtFront(header);
        networkRequest->setNextHeader(GEO_NETWORKING_BTP_B);
        packet->addTagIfAbsent<PacketProtocolTag>()->setProtocol(&BtpProtocol::btpB);
    }
    EV_DETAIL << "Submitted " << (request->getInteractive() ? "BTP-A" : "BTP-B") << " treeId=" << packet->getTreeId()
              << " destinationPort=" << request->getDestinationPort() << " to GeoNetworking\n";
    send(packet, "lowerLayerOut");
}

void Btp::deliver(Packet *packet)
{
    const auto networkIndication = packet->findTag<GeoNetworkingInd>();
    const auto nextHeader = networkIndication ? networkIndication->getNextHeader() : GEO_NETWORKING_ANY;
    const bool interactive = nextHeader == GEO_NETWORKING_BTP_A;
    if (!interactive && nextHeader != GEO_NETWORKING_BTP_B) {
        drop(packet, NO_PROTOCOL_FOUND);
        return;
    }
    const auto headerLength = B(BtpSocket::headerBytes);
    if (packet->getDataLength() < headerLength) {
        drop(packet, INCORRECTLY_RECEIVED);
        return;
    }
    Ptr<const BtpHeader> header;
    if (interactive)
        header = packet->popAtFront<BtpAHeader>(headerLength, Chunk::PF_ALLOW_INCORRECT);
    else
        header = packet->popAtFront<BtpBHeader>(headerLength, Chunk::PF_ALLOW_INCORRECT);
    const auto binding = bindings.find(header->getDestinationPort());
    if (!header->isCorrect() || binding == bindings.end()) {
        drop(packet, header->isCorrect() ? NO_PROTOCOL_FOUND : INCORRECTLY_RECEIVED);
        return;
    }
    const auto socket = socketIds.find(binding->second);
    if (socket != socketIds.end() && socket->second == -1) {
        drop(packet, NO_PROTOCOL_FOUND);
        return;
    }
    const auto payloadProtocol = interactive ? nullptr : BtpProtocol::getBtpBPortProtocolGroup()->findProtocol(header->getDestinationPort());
    packet->removeTagIfPresent<PacketProtocolTag>();
    if (payloadProtocol)
        packet->addTag<PacketProtocolTag>()->setProtocol(payloadProtocol);
    const auto indication = packet->addTagIfAbsent<BtpInd>();
    indication->setInteractive(interactive);
    indication->setDestinationPort(header->getDestinationPort());
    indication->setSourcePort(interactive ? staticPtrCast<const BtpAHeader>(header)->getSourcePort() : 0);
    indication->setDestinationPortInfo(interactive ? 0 : staticPtrCast<const BtpBHeader>(header)->getDestinationPortInfo());
    if (socket != socketIds.end())
        packet->addTagIfAbsent<SocketInd>()->setSocketId(socket->second);
    EV_DETAIL << "Delivered " << (interactive ? "BTP-A" : "BTP-B") << " treeId=" << packet->getTreeId()
              << " destinationPort=" << header->getDestinationPort() << " via upperLayerOut[" << binding->second << "]\n";
    send(packet, "upperLayerOut", binding->second);
}

void Btp::drop(Packet *packet, PacketDropReason reason)
{
    EV_DETAIL << "Dropped BTP packet " << packet->getName() << " treeId=" << packet->getTreeId()
              << " reason=" << cEnum::get("inet::PacketDropReason")->getStringFor(reason) << "\n";
    PacketDropDetails details;
    details.setReason(reason);
    emit(packetDroppedSignal, packet, &details);
    delete packet;
}

} // namespace inet
