//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/its/MapemService.h"

#include "inet/applications/its/ItsInfrastructureProtocol.h"
#include "inet/common/ProtocolTag_m.h"

#include "inet/common/packet/Packet.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/networklayer/geonetworking/GeoNetworking.h"
#include "inet/networklayer/geonetworking/GeoNetworkingReq_m.h"
#include "inet/transportlayer/contract/btp/BtpPortTag_m.h"

namespace inet {

Define_Module(MapemService);

const simsignal_t MapemService::mapemSubmittedSignal = registerSignal("mapemSubmitted");
const simsignal_t MapemService::mapemReceivedSignal = registerSignal("mapemReceived");

MapemService::~MapemService()
{
    socket.close();
    cancelAndDelete(repeatTimer);
}

void MapemService::initialize(int stage)
{
    SimpleModule::initialize(stage);
    if (stage == INITSTAGE_LOCAL) {
        const auto id = par("stationId").intValue();
        repeatInterval = par("repeatInterval");
        if (id < 0 || id > UINT32_MAX || repeatInterval <= SIMTIME_ZERO)
            throw cRuntimeError("Invalid MAPEM station ID or repeat interval");
        stationId = id;
        repeatTimer = new cMessage("repeatMapem");
    }
    else if (stage == INITSTAGE_LAST) {
        socket.setOutputGate(gate("lowerLayerOut"));
        socket.setCallback(this);
        socket.bind(its::Mapem::port);
    }
}

bool MapemService::publish(its::Mapem message)
{
    Enter_Method("publish MAPEM");
    message.stationId = stationId;
    std::vector<uint8_t> encoded;
    try {
        encoded = message.encode();
    }
    catch (const cRuntimeError& error) {
        EV_WARN << "Invalid MAPEM topology: " << error.what() << endl;
        return false;
    }
    if (encoded.size() + BtpSocket::headerBytes > GeoNetworking::maxSduBytes) {
        EV_WARN << "MAPEM topology exceeds the GeoNetworking SDU limit" << endl;
        return false;
    }
    topology = std::move(encoded);
    rescheduleAfter(repeatInterval, repeatTimer);
    submitTopology();
    return true;
}

void MapemService::terminate()
{
    Enter_Method("terminate MAPEM");
    cancelEvent(repeatTimer);
    topology.clear();
}

void MapemService::submitTopology()
{
    auto packet = new Packet("MAPEM", makeShared<BytesChunk>(topology));
    packet->addTag<PacketProtocolTag>()->setProtocol(&its::InfrastructureProtocol::mapem);
    socket.prepareDatagram(packet, its::Mapem::port);
    auto request = packet->addTag<GeoNetworkingReq>();
    request->setLifetime(SimTime(1));
    request->setTrafficClass(2);
    emit(mapemSubmittedSignal, packet);
    socket.send(packet);
}

void MapemService::handleMessage(cMessage *message)
{
    if (message == repeatTimer) {
        scheduleAfter(repeatInterval, repeatTimer);
        submitTopology();
    }
    else
        socket.processMessage(message);
}

void MapemService::socketDataArrived(BtpSocket *, Packet *packet, const BtpInd& indication)
{
    const std::unique_ptr<Packet> owned(packet);
    const auto geo = packet->findTag<GeoNetworkingInd>();
    if (indication.getInteractive() || indication.getDestinationPort() != its::Mapem::port || !geo || geo->getGeoBroadcast())
        return;
    std::optional<its::Mapem> decoded;
    try {
        decoded = its::Mapem::decode(packet->peekDataAsBytes()->getBytes());
    }
    catch (const cRuntimeError& error) {
        EV_WARN << "Dropping MAPEM: " << error.what() << endl;
        return;
    }
    its::InfrastructureMessageIndication<its::Mapem> details(*decoded);
    emit(mapemReceivedSignal, packet, &details);
}

} // namespace inet
