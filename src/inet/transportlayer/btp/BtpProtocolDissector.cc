//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/transportlayer/btp/BtpProtocolDissector.h"

#include "inet/common/ProtocolGroup.h"
#include "inet/common/packet/dissector/ProtocolDissectorRegistry.h"
#include "inet/transportlayer/btp/BtpHeader_m.h"
#include "inet/transportlayer/contract/btp/BtpProtocol.h"

namespace inet {

Register_Protocol_Dissector(&BtpProtocol::btpA, BtpProtocolDissector);
Register_Protocol_Dissector(&BtpProtocol::btpB, BtpProtocolDissector);

void BtpProtocolDissector::dissect(Packet *packet, const Protocol *protocol, ICallback& callback) const
{
    callback.startProtocolDataUnit(protocol);
    const Protocol *payloadProtocol = nullptr;
    if (packet->getDataLength() < B(4))
        callback.markIncorrect();
    else {
        Ptr<const BtpHeader> header;
        if (protocol == &BtpProtocol::btpA)
            header = packet->popAtFront<BtpAHeader>(B(4), Chunk::PF_ALLOW_INCORRECT);
        else
            header = packet->popAtFront<BtpBHeader>(B(4), Chunk::PF_ALLOW_INCORRECT);
        if (!header->isCorrect())
            callback.markIncorrect();
        else if (protocol == &BtpProtocol::btpB)
            payloadProtocol = BtpProtocol::getBtpBPortProtocolGroup()->findProtocol(header->getDestinationPort());
        callback.visitChunk(header, protocol);
    }
    if (packet->getDataLength() > B(0))
        callback.dissectPacket(packet, payloadProtocol);
    else if (payloadProtocol != nullptr)
        callback.markIncorrect();
    callback.endProtocolDataUnit(protocol);
}

} // namespace inet
