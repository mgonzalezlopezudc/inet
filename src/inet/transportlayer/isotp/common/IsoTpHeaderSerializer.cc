//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/transportlayer/isotp/common/IsoTpHeaderSerializer.h"

#include "inet/common/packet/serializer/ChunkSerializerRegistry.h"
#include "inet/transportlayer/isotp/common/IsoTpHeader_m.h"

namespace inet {
namespace isotp {

Register_Serializer(IsoTpHeader, IsoTpHeaderSerializer);

void IsoTpHeaderSerializer::serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const
{
    const auto& hdr = staticPtrCast<const IsoTpHeader>(chunk);
    if (hdr->getExtendedAddressing())
        stream.writeUint8(hdr->getTargetAddress());

    switch (hdr->getPciType()) {
        case ISOTP_SF: {
            uint32_t len = hdr->getDataLength();
            if (len <= 7 && !(hdr->getExtendedAddressing() && len == 7)) {
                stream.writeUint8(static_cast<uint8_t>(len & 0x0FU));
            }
            else {
                stream.writeUint8(0x00);
                stream.writeUint8(static_cast<uint8_t>(len & 0xFFU));
            }
            break;
        }
        case ISOTP_FF: {
            uint32_t len = hdr->getDataLength();
            if (len <= 4095) {
                stream.writeUint8(static_cast<uint8_t>(0x10U | ((len >> 8) & 0x0FU)));
                stream.writeUint8(static_cast<uint8_t>(len & 0xFFU));
            }
            else {
                stream.writeUint8(0x10);
                stream.writeUint8(0x00);
                stream.writeUint32Be(len);
            }
            break;
        }
        case ISOTP_CF:
            stream.writeUint8(static_cast<uint8_t>(0x20U | (hdr->getSequenceNumber() & 0x0FU)));
            break;
        case ISOTP_FC:
            stream.writeUint8(static_cast<uint8_t>(0x30U | (static_cast<uint8_t>(hdr->getFlowStatus()) & 0x0FU)));
            stream.writeUint8(hdr->getBlockSize());
            stream.writeUint8(hdr->getStMin());
            break;
        default:
            throw cRuntimeError("Unknown IsoTpPciType %d", (int)hdr->getPciType());
    }
}

const Ptr<Chunk> IsoTpHeaderSerializer::deserializeFields(MemoryInputStream& stream, const std::type_info&) const
{
    auto hdr = makeShared<IsoTpHeader>();
    if (stream.getRemainingLength() < B(1)) {
        hdr->setChunkLength(B(0));
        hdr->markIncomplete();
        return hdr;
    }
    uint8_t b0 = stream.readUint8();
    uint8_t pci = (b0 >> 4) & 0x0FU;
    uint8_t low = b0 & 0x0FU;

    switch (pci) {
        case 0: // SF
            hdr->setPciType(ISOTP_SF);
            if (low != 0) {
                hdr->setChunkLength(B(1));
                hdr->setDataLength(low);
            }
            else if (stream.getRemainingLength() >= B(1)) {
                hdr->setChunkLength(B(2));
                hdr->setDataLength(stream.readUint8());
            }
            else {
                hdr->setChunkLength(B(1));
                hdr->markIncomplete();
            }
            break;
        case 1: { // FF
            hdr->setPciType(ISOTP_FF);
            if (stream.getRemainingLength() < B(1)) {
                hdr->setChunkLength(B(1));
                hdr->markIncomplete();
                break;
            }
            uint8_t b1 = stream.readUint8();
            uint32_t len12 = (static_cast<uint32_t>(low) << 8) | b1;
            if (len12 != 0) {
                hdr->setChunkLength(B(2));
                hdr->setDataLength(len12);
            }
            else if (stream.getRemainingLength() >= B(4)) {
                hdr->setChunkLength(B(6));
                hdr->setDataLength(stream.readUint32Be());
            }
            else {
                hdr->setChunkLength(B(2));
                hdr->markIncomplete();
            }
            break;
        }
        case 2: // CF
            hdr->setPciType(ISOTP_CF);
            hdr->setChunkLength(B(1));
            hdr->setSequenceNumber(low);
            break;
        case 3: // FC
            hdr->setPciType(ISOTP_FC);
            if (stream.getRemainingLength() < B(2)) {
                hdr->setChunkLength(B(1));
                hdr->markIncomplete();
                break;
            }
            hdr->setChunkLength(B(3));
            hdr->setFlowStatus(static_cast<IsoTpFlowStatus>(low));
            hdr->setBlockSize(stream.readUint8());
            hdr->setStMin(stream.readUint8());
            break;
        default:
            hdr->setChunkLength(B(1));
            hdr->markIncorrect();
            break;
    }
    return hdr;
}

} // namespace isotp
} // namespace inet
