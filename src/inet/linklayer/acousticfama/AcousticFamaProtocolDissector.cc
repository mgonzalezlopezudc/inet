// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/ProtocolGroup.h"
#include "inet/common/packet/dissector/ProtocolDissectorRegistry.h"
#include "inet/linklayer/acousticfama/AcousticFamaFrameCodec.h"

namespace inet {

class AcousticFamaProtocolDissector : public ProtocolDissector
{
  public:
    void dissect(Packet *packet, const Protocol *protocol, ICallback& callback) const override
    {
        callback.startProtocolDataUnit(protocol);
        const auto header = readAcousticFamaFrame(*packet);
        if (!header) {
            callback.markIncorrect();
            if (packet->getDataLength() != b(0)) {
                auto frame = packet->peekData(Chunk::PF_ALLOW_ALL & ~Chunk::PF_ALLOW_NULLPTR);
                packet->setFrontOffset(packet->getBackOffset());
                callback.visitChunk(frame, protocol);
            }
        }
        else {
            packet->popAtFront(header->getChunkLength());
            callback.visitChunk(header, protocol);
            // Protected DATA carries an extra FCS covering only the identity header.
            if (header->getVersion() == 2)
                callback.visitChunk(packet->popAtFront<AcousticFamaTrailer>(B(4)), protocol);
            const auto trailer = packet->popAtBack<AcousticFamaTrailer>(B(4));
            if (header->getPayloadLength() != 0) {
                auto payloadProtocol = ProtocolGroup::getEthertypeProtocolGroup()->getProtocol(header->getEtherType());
                callback.dissectPacket(packet, payloadProtocol);
            }
            callback.visitChunk(trailer, protocol);
        }
        callback.endProtocolDataUnit(protocol);
    }
};

Register_Protocol_Dissector(&acousticFamaProtocol, AcousticFamaProtocolDissector);

} // namespace inet
