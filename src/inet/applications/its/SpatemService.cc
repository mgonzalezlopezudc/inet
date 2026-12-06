//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/its/SpatemService.h"

#include "inet/applications/its/ItsInfrastructureProtocol.h"
#include "inet/common/ProtocolTag_m.h"

#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/geonetworking/GeoNetworking.h"
#include "inet/networklayer/geonetworking/GeoNetworkingReq_m.h"
#include "inet/transportlayer/contract/btp/BtpPortTag_m.h"

namespace inet {

Define_Module(SpatemService);

const simsignal_t SpatemService::spatemSubmittedSignal = registerSignal("spatemSubmitted");
const simsignal_t SpatemService::spatemReceivedSignal = registerSignal("spatemReceived");

void SpatemService::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        const auto id = par("stationId").intValue();
        if (id < 0 || id > UINT32_MAX)
            throw cRuntimeError("Invalid SPATEM station ID");
        stationId = id;
    }
    else if (stage == INITSTAGE_LAST) {
        socket.setOutputGate(gate("lowerLayerOut"));
        socket.setCallback(this);
        socket.bind(its::Spatem::port);
    }
}

bool SpatemService::publish(its::Spatem message)
{
    Enter_Method("publish SPATEM");
    message.stationId = stationId;
    std::vector<uint8_t> encoded;
    try {
        encoded = message.encode();
    }
    catch (const cRuntimeError& error) {
        EV_WARN << "Invalid SPATEM signal state: " << error.what() << endl;
        return false;
    }
    if (encoded.size() + BtpSocket::headerBytes > GeoNetworking::maxSduBytes)
        return false;
    auto packet = new Packet("SPATEM", makeShared<BytesChunk>(encoded));
    packet->addTag<PacketProtocolTag>()->setProtocol(&its::InfrastructureProtocol::spatem);
    socket.prepareDatagram(packet, its::Spatem::port);
    auto request = packet->addTag<GeoNetworkingReq>();
    request->setLifetime(SimTime(100, SIMTIME_MS));
    request->setTrafficClass(1);
    emit(spatemSubmittedSignal, packet);
    socket.send(packet);
    return true;
}

void SpatemService::socketDataArrived(BtpSocket *, Packet *packet, const BtpInd& indication)
{
    const std::unique_ptr<Packet> owned(packet);
    const auto geo = packet->findTag<GeoNetworkingInd>();
    if (indication.getInteractive() || indication.getDestinationPort() != its::Spatem::port || !geo || geo->getGeoBroadcast())
        return;
    std::optional<its::Spatem> decoded;
    try {
        decoded = its::Spatem::decode(packet->peekDataAsBytes()->getBytes());
    }
    catch (const cRuntimeError& error) {
        EV_WARN << "Dropping SPATEM: " << error.what() << endl;
        return;
    }
    its::InfrastructureMessageIndication<its::Spatem> details(*decoded);
    emit(spatemReceivedSignal, packet, &details);
}

} // namespace inet
