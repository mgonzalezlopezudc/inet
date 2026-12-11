//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/transportlayer/btp/BtpProtocolPrinter.h"

#include "inet/common/packet/printer/ProtocolPrinterRegistry.h"
#include "inet/transportlayer/btp/BtpHeader_m.h"
#include "inet/transportlayer/contract/btp/BtpProtocol.h"

namespace inet {

Register_Protocol_Printer(&BtpProtocol::btpA, BtpProtocolPrinter);
Register_Protocol_Printer(&BtpProtocol::btpB, BtpProtocolPrinter);

void BtpProtocolPrinter::print(const Ptr<const Chunk>& chunk, const Protocol *, const cMessagePrinter::Options *, Context& context) const
{
    if (auto header = dynamicPtrCast<const BtpAHeader>(chunk)) {
        context.sourceColumn << header->getSourcePort();
        context.destinationColumn << header->getDestinationPort();
        context.infoColumn << "BTP-A " << header->getSourcePort() << "->" << header->getDestinationPort();
    }
    else if (auto header = dynamicPtrCast<const BtpBHeader>(chunk)) {
        context.destinationColumn << header->getDestinationPort();
        context.infoColumn << "BTP-B destination " << header->getDestinationPort()
                           << ", information " << header->getDestinationPortInfo();
    }
    else
        context.infoColumn << "(BTP) " << chunk;
}

} // namespace inet
