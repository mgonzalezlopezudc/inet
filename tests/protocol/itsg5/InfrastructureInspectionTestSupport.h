//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_INFRASTRUCTUREINSPECTIONTESTSUPPORT_H
#define __INET_INFRASTRUCTUREINSPECTIONTESTSUPPORT_H

#include "inet/common/ProtocolTag_m.h"
#include "inet/linklayer/ieee80211/mac/Ieee80211Frame_m.h"
#include "inet/networklayer/geonetworking/GeoNetworking.h"
#include "inet/common/packet/PacketFilter.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/common/packet/dissector/PacketDissector.h"
#include "inet/common/packet/printer/PacketPrinter.h"
#include "inet/transportlayer/contract/btp/BtpProtocol.h"

namespace inet::protocoltest {

inline bool isSingleHopToPort(const Packet *packet, uint16_t port)
{
    const auto mac = packet->peekAtFront<ieee80211::Ieee80211DataHeader>();
    const auto offset = mac->getChunkLength() + B(8); // LLC/SNAP
    const auto common = packet->peekAt<GeoNetworkingCommonHeader>(offset + B(4));
    if (common->getNextHeader() != GEO_NETWORKING_BTP_B || common->getHeaderType() != GEO_NETWORKING_TOPOLOGICAL_BROADCAST || common->getHeaderSubtype() != 0 ||
            packet->peekAt<GeoNetworkingBasicHeader>(offset)->getRemainingHopLimit() != 1)
        return false;
    const auto bytes = packet->peekDataAt<BytesChunk>(offset + B(40), B(2))->getBytes();
    return bytes[0] == (port >> 8) && bytes[1] == (port & 0xff);
}

inline void checkBtpBInspection(uint16_t port, const std::vector<uint8_t>& payload, const char *expression, const char *printedFields)
{
    std::vector<uint8_t> bytes{static_cast<uint8_t>(port >> 8), static_cast<uint8_t>(port), 0, 0};
    bytes.insert(bytes.end(), payload.begin(), payload.end());
    Packet valid("BTP-B infrastructure payload", makeShared<BytesChunk>(bytes));
    valid.addTag<PacketProtocolTag>()->setProtocol(&BtpProtocol::btpB);
    PacketFilter filter;
    filter.setExpression(expression);
    if (!filter.matches(&valid) || PacketPrinter().printPacketToString(&valid).find(printedFields) == std::string::npos)
        throw cRuntimeError("BTP-B inspection did not expose the expected fields on port %u", unsigned(port));

    Packet interactive("Same port in BTP-A", makeShared<BytesChunk>(bytes));
    interactive.addTag<PacketProtocolTag>()->setProtocol(&BtpProtocol::btpA);
    if (filter.matches(&interactive))
        throw cRuntimeError("BTP-A matched a BTP-B payload protocol on port %u", unsigned(port));

    bytes.pop_back();
    Packet truncated("Truncated facilities payload", makeShared<BytesChunk>(bytes));
    truncated.addTag<PacketProtocolTag>()->setProtocol(&BtpProtocol::btpB);
    if (filter.matches(&truncated) || truncated.peekDataAsBytes()->getBytes() != bytes)
        throw cRuntimeError("BTP-B inspection accepted or modified truncated bytes on port %u", unsigned(port));

    bytes.resize(4);
    Packet missing("Missing facilities payload", makeShared<BytesChunk>(bytes));
    PacketDissector::PduTreeBuilder builder;
    PacketDissector(ProtocolDissectorRegistry::getInstance(), builder).dissectPacket(&missing, &BtpProtocol::btpB);
    if (builder.getTopLevelPdu()->isCorrect() || missing.peekDataAsBytes()->getBytes() != bytes)
        throw cRuntimeError("BTP-B inspection accepted or modified a header-only packet on port %u", unsigned(port));
}

} // namespace inet::protocoltest

#endif
