//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/can/common/CanProtocolPrinter.h"

#include <iomanip>

#include "inet/common/packet/printer/PacketPrinter.h"
#include "inet/common/packet/printer/ProtocolPrinterRegistry.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"
#include "inet/linklayer/can/common/CanProtocol.h"

namespace inet {
namespace can {

Register_Protocol_Printer(&can::protocol, CanProtocolPrinter);

void CanProtocolPrinter::print(const Ptr<const Chunk>& chunk, const Protocol *protocol, const cMessagePrinter::Options *options, Context& context) const
{
    if (auto header = dynamicPtrCast<const CanFrameHeader>(chunk)) {
        context.infoColumn << "CAN";
        switch (header->getFrameFormat()) {
            case CAN_CBFF: context.infoColumn << " CC-Base"; break;
            case CAN_CEFF: context.infoColumn << " CC-Ext"; break;
            case CAN_FBFF: context.infoColumn << " FD-Base"; break;
            case CAN_FEFF: context.infoColumn << " FD-Ext"; break;
            case CAN_XL:   context.infoColumn << " XL"; break;
        }
        context.infoColumn << " id=0x" << std::hex << header->getCanId() << std::dec
                           << " len=" << header->getPayloadLength();
        if (header->getRtr())
            context.infoColumn << " RTR";
        if (header->getBrs())
            context.infoColumn << " BRS";
        if (header->getEsi())
            context.infoColumn << " ESI";
        if (header->getXlf())
            context.infoColumn << " vcid=" << static_cast<unsigned>(header->getVcid())
                               << " sdt=0x" << std::hex << static_cast<unsigned>(header->getSdt()) << std::dec;
    }
    else
        context.infoColumn << "(CAN) " << chunk;
}

} // namespace can
} // namespace inet
