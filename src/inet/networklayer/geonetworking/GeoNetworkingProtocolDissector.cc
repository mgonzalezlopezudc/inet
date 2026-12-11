//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/networklayer/geonetworking/GeoNetworkingProtocolDissector.h"

#include "inet/common/ProtocolGroup.h"
#include "inet/common/packet/dissector/ProtocolDissectorRegistry.h"
#include "inet/networklayer/geonetworking/GeoNetworking.h"
#include "inet/networklayer/geonetworking/GeoNetworkingBasicHeader_m.h"

namespace inet {

Register_Protocol_Dissector(&GeoNetworking::protocol, GeoNetworkingProtocolDissector);

void GeoNetworkingProtocolDissector::dissect(Packet *packet, const Protocol *protocol, ICallback& callback) const
{
    callback.startProtocolDataUnit(protocol);
    if (packet->getDataLength() < B(4)) {
        callback.markIncorrect();
        if (packet->getDataLength() > B(0))
            callback.dissectPacket(packet, nullptr);
        callback.endProtocolDataUnit(protocol);
        return;
    }

    const auto basic = packet->popAtFront<GeoNetworkingBasicHeader>(B(4), Chunk::PF_ALLOW_INCORRECT);
    callback.visitChunk(basic, protocol);
    if (!basic->isCorrect() || basic->getVersion() != 1)
        callback.markIncorrect();
    if (basic->getNextHeader() != 1 || packet->getDataLength() < B(8)) {
        if (basic->getNextHeader() == 1)
            callback.markIncorrect();
        if (packet->getDataLength() > B(0))
            callback.dissectPacket(packet, nullptr);
        callback.endProtocolDataUnit(protocol);
        return;
    }

    const auto common = packet->popAtFront<GeoNetworkingCommonHeader>(B(8), Chunk::PF_ALLOW_INCORRECT);
    callback.visitChunk(common, protocol);
    if (!common->isCorrect())
        callback.markIncorrect();

    B extendedLength;
    if (common->getHeaderType() == GEO_NETWORKING_BEACON && common->getHeaderSubtype() == 0)
        extendedLength = B(24);
    else if (common->getHeaderType() == GEO_NETWORKING_TOPOLOGICAL_BROADCAST && common->getHeaderSubtype() == 0)
        extendedLength = B(28);
    else if (common->getHeaderType() == GEO_NETWORKING_GEOBROADCAST && common->getHeaderSubtype() <= GEO_NETWORKING_ELLIPSE)
        extendedLength = B(44);

    if (extendedLength == B(0) || packet->getDataLength() < extendedLength) {
        callback.markIncorrect();
        if (packet->getDataLength() > B(0))
            callback.dissectPacket(packet, nullptr);
        callback.endProtocolDataUnit(protocol);
        return;
    }

    Ptr<const Chunk> extended;
    if (common->getHeaderType() == GEO_NETWORKING_BEACON)
        extended = packet->popAtFront<GeoNetworkingBeaconHeader>(extendedLength, Chunk::PF_ALLOW_INCORRECT);
    else if (common->getHeaderType() == GEO_NETWORKING_TOPOLOGICAL_BROADCAST)
        extended = packet->popAtFront<GeoNetworkingShbHeader>(extendedLength, Chunk::PF_ALLOW_INCORRECT);
    else
        extended = packet->popAtFront<GeoNetworkingGbcHeader>(extendedLength, Chunk::PF_ALLOW_INCORRECT);
    callback.visitChunk(extended, protocol);
    if (!extended->isCorrect())
        callback.markIncorrect();

    const auto originalBackOffset = packet->getBackOffset();
    const auto requestedLength = B(common->getPayloadLength());
    const bool incomplete = requestedLength > packet->getDataLength();
    if (incomplete)
        callback.markIncorrect();
    else
        packet->setBackOffset(packet->getFrontOffset() + requestedLength);
    if (packet->getDataLength() > B(0)) {
        auto nextProtocol = incomplete ? nullptr : GeoNetworking::getNextHeaderProtocolGroup()->findProtocol(common->getNextHeader());
        callback.dissectPacket(packet, nextProtocol);
    }
    packet->setBackOffset(originalBackOffset);
    callback.endProtocolDataUnit(protocol);
}

} // namespace inet
