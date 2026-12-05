//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/transportlayer/isotp/common/IsoTpProtocolPrinter.h"

#include "inet/common/packet/printer/PacketPrinter.h"
#include "inet/common/packet/printer/ProtocolPrinterRegistry.h"
#include "inet/transportlayer/isotp/common/IsoTpHeader_m.h"
#include "inet/transportlayer/contract/isotp/IsoTpProtocol.h"

namespace inet {
namespace isotp {

Register_Protocol_Printer(&isotp::protocol, IsoTpProtocolPrinter);

void IsoTpProtocolPrinter::print(const Ptr<const Chunk>& chunk, const Protocol *protocol, const cMessagePrinter::Options *options, Context& context) const
{
    if (auto hdr = dynamicPtrCast<const IsoTpHeader>(chunk)) {
        switch (hdr->getPciType()) {
            case ISOTP_SF:
                context.infoColumn << "ISO-TP SF len=" << hdr->getDataLength();
                break;
            case ISOTP_FF:
                context.infoColumn << "ISO-TP FF len=" << hdr->getDataLength();
                break;
            case ISOTP_CF:
                context.infoColumn << "ISO-TP CF sn=" << (int)hdr->getSequenceNumber();
                break;
            case ISOTP_FC:
                context.infoColumn << "ISO-TP FC fs=" << (int)hdr->getFlowStatus()
                                   << " bs=" << (int)hdr->getBlockSize()
                                   << " stmin=" << (int)hdr->getStMin();
                break;
        }
    }
    else
        context.infoColumn << "(ISO-TP) " << chunk;
}

} // namespace isotp
} // namespace inet
