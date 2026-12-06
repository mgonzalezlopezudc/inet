//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/applications/its/ItsInfrastructureProtocol.h"

#include "inet/applications/its/MapemPacket_m.h"
#include "inet/applications/its/SpatemPacket_m.h"
#include "inet/common/ProtocolGroup.h"
#include "inet/common/packet/dissector/ProtocolDissectorRegistry.h"
#include "inet/common/packet/printer/ProtocolPrinterRegistry.h"
#include "inet/transportlayer/contract/btp/BtpProtocol.h"

namespace inet::its {

const Protocol InfrastructureProtocol::mapem("mapem", "MAPEM");
const Protocol InfrastructureProtocol::spatem("spatem", "SPATEM");

namespace {

void registerBtpBPort(int port, const Protocol& protocol)
{
    auto group = BtpProtocol::getBtpBPortProtocolGroup();
    const auto existing = group->findProtocol(port);
    if (existing && existing != &protocol)
        throw cRuntimeError("BTP-B destination port %d is already registered", port);
    if (!existing)
        group->addProtocol(port, &protocol);
}

class InfrastructureProtocolDissector : public ProtocolDissector
{
  public:
    void dissect(Packet *packet, const Protocol *protocol, ICallback& callback) const override
    {
        callback.startProtocolDataUnit(protocol);
        Ptr<const Chunk> chunk;
        try {
            const auto length = packet->getDataLength();
            if (protocol == &InfrastructureProtocol::mapem)
                chunk = packet->popAtFront<MapemPacket>(length, Chunk::PF_ALLOW_REINTERPRETATION);
            else
                chunk = packet->popAtFront<SpatemPacket>(length, Chunk::PF_ALLOW_REINTERPRETATION);
        }
        catch (const cRuntimeError&) {
            callback.markIncorrect();
        }
        if (chunk)
            callback.visitChunk(chunk, protocol);
        else
            callback.dissectPacket(packet, nullptr);
        callback.endProtocolDataUnit(protocol);
    }
};

class InfrastructureProtocolPrinter : public ProtocolPrinter
{
  public:
    void print(const Ptr<const Chunk>& chunk, const Protocol *, const cMessagePrinter::Options *, Context& context) const override
    {
        if (const auto map = dynamicPtrCast<const MapemPacket>(chunk)) {
            context.typeColumn << "MAPEM";
            context.infoColumn << "intersection:" << map->getIntersection().id << " geometryRevision:" << unsigned(map->getGeometryRevision())
                               << " lanes:" << map->getLanesArraySize();
        }
        else if (const auto state = dynamicPtrCast<const SpatemPacket>(chunk)) {
            context.typeColumn << "SPATEM";
            context.infoColumn << "intersection:" << state->getIntersection().id << " geometryRevision:" << unsigned(state->getGeometryRevision());
            for (const auto& movement : state->getSpatem().movements) {
                context.infoColumn << " group:" << unsigned(movement.group) << " phase:" << unsigned(movement.getPhase());
                if (movement.minEndTime)
                    context.infoColumn << " minEndTime:" << *movement.minEndTime;
            }
        }
    }
};

} // namespace

EXECUTE_PRE_NETWORK_SETUP(
    registerBtpBPort(Mapem::port, InfrastructureProtocol::mapem);
    registerBtpBPort(Spatem::port, InfrastructureProtocol::spatem);
)

Register_Protocol_Dissector(&InfrastructureProtocol::mapem, InfrastructureProtocolDissector);
Register_Protocol_Dissector(&InfrastructureProtocol::spatem, InfrastructureProtocolDissector);
Register_Protocol_Printer(&InfrastructureProtocol::mapem, InfrastructureProtocolPrinter);
Register_Protocol_Printer(&InfrastructureProtocol::spatem, InfrastructureProtocolPrinter);

} // namespace inet::its
