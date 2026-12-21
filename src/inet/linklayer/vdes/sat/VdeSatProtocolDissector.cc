// SPDX-License-Identifier: LGPL-3.0-or-later

#include "inet/common/packet/dissector/ProtocolDissectorRegistry.h"
#include "inet/linklayer/vdes/sat/VdeSatFrameCodec.h"
#include "inet/linklayer/vdes/ter/VdeTerDataFragment_m.h"
#include "inet/physicallayer/wireless/vdes/VdesModeReq_m.h"

namespace inet::vdes::sat {

class VdeSatProtocolDissector : public ProtocolDissector
{
  public:
    void dissect(Packet *packet, const Protocol *protocol, ICallback& callback) const override
    {
        callback.startProtocolDataUnit(protocol);
        if (packet->getDataLength() == b(0))
            callback.markIncorrect();
        else {
            // The socket delivers typed indications under the same protocol tag.
            auto data = packet->peekData(Chunk::PF_ALLOW_ALL & ~Chunk::PF_ALLOW_NULLPTR);
            if (packet->hasBitError() || !data->isCorrect() || !data->isComplete() || !data->isProperlyRepresented())
                callback.markIncorrect();
            else if (!dynamicPtrCast<const VdeSatShortDelivery>(data) && !dynamicPtrCast<const ter::VdeTerSegmentData>(data)) {
                const auto mode = packet->findTag<physicallayer::VdesModeReq>();
                const auto message = mode ? decodeVdeSatFrame(mode->getLinkId(), *packet) : decodeVdeSatFrame(*packet);
                if (message) {
                    callback.visitChunk(message, protocol);
                    data = packet->peekDataAt(message->getChunkLength(), packet->getDataLength() - message->getChunkLength());
                }
                else
                    callback.markIncorrect();
            }
            // Preserve the padding and CRC, or the whole indication or rejected block.
            packet->setFrontOffset(packet->getBackOffset());
            callback.visitChunk(data, protocol);
        }
        callback.endProtocolDataUnit(protocol);
    }
};

Register_Protocol_Dissector(&vdeSatProtocol, VdeSatProtocolDissector);

} // namespace inet::vdes::sat
