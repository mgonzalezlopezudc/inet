//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_INFRASTRUCTUREINSPECTIONTESTSUPPORT_H
#define __INET_INFRASTRUCTUREINSPECTIONTESTSUPPORT_H

#include "inet/common/ProtocolTag_m.h"
#include "inet/common/packet/PacketFilter.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/common/packet/dissector/PacketDissector.h"
#include "inet/common/packet/printer/PacketPrinter.h"
#include "inet/transportlayer/contract/btp/BtpProtocol.h"

namespace inet::protocoltest {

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
