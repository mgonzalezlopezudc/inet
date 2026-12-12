//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/can/common/CanFrameHeaderSerializer.h"

#include "inet/common/packet/serializer/ChunkSerializerRegistry.h"
#include "inet/linklayer/can/common/CanBitTiming.h"
#include "inet/linklayer/can/common/CanFrameHeader_m.h"

namespace inet {
namespace can {

namespace {

// Linux include/uapi/linux/can.h & LINKTYPE_CAN_SOCKETCAN (DLT 227) constants
constexpr uint32_t SOCKETCAN_EFF_FLAG = 0x80000000U;
constexpr uint32_t SOCKETCAN_RTR_FLAG = 0x40000000U;
constexpr uint32_t SOCKETCAN_ERR_FLAG = 0x20000000U;
constexpr uint32_t SOCKETCAN_SFF_MASK = 0x000007FFU;
constexpr uint32_t SOCKETCAN_EFF_MASK = 0x1FFFFFFFU;

constexpr uint8_t SOCKETCAN_FD_BRS = 0x01U;
constexpr uint8_t SOCKETCAN_FD_ESI = 0x02U;
constexpr uint8_t SOCKETCAN_FD_FDF = 0x04U;

constexpr uint8_t SOCKETCAN_XL_SEC = 0x01U;
constexpr uint8_t SOCKETCAN_XL_RRS = 0x02U;
constexpr uint8_t SOCKETCAN_XL_XLF = 0x80U;
constexpr unsigned SOCKETCAN_XL_VCID_OFFSET = 16U;

} // namespace

Register_Serializer(CanFrameHeader, CanFrameHeaderSerializer);

void CanFrameHeaderSerializer::serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const
{
    const auto& header = staticPtrCast<const CanFrameHeader>(chunk);
    CanFrameFormat fmt = header->getFrameFormat();

    if (fmt == CAN_XL) {
        // LINKTYPE_CAN_SOCKETCAN CAN XL (12 B): prio BE, flags, sdt, len LE, af LE
        uint32_t prio = (static_cast<uint32_t>(header->getVcid()) << SOCKETCAN_XL_VCID_OFFSET)
                | (header->getCanId() & SOCKETCAN_SFF_MASK);
        uint8_t flags = SOCKETCAN_XL_XLF;
        if (header->getSec())
            flags |= SOCKETCAN_XL_SEC;
        if (header->getRrs())
            flags |= SOCKETCAN_XL_RRS;
        stream.writeUint32Be(prio);
        stream.writeUint8(flags);
        stream.writeUint8(header->getSdt());
        stream.writeUint16Le(header->getPayloadLength());
        stream.writeUint32Le(header->getAf());
        return;
    }

    // Classical CAN or CAN FD (8 B): can_id BE, len, flags/pad, res0, len8_dlc/res1
    bool isExt = (fmt == CAN_CEFF || fmt == CAN_FEFF);
    bool isFd = (fmt == CAN_FBFF || fmt == CAN_FEFF);
    uint32_t rawId = isExt ? ((header->getCanId() & SOCKETCAN_EFF_MASK) | SOCKETCAN_EFF_FLAG)
                           : (header->getCanId() & SOCKETCAN_SFF_MASK);
    if (!isFd && header->getRtr())
        rawId |= SOCKETCAN_RTR_FLAG;
    if (!isFd && header->getErr())
        rawId |= SOCKETCAN_ERR_FLAG;

    stream.writeUint32Be(rawId);
    stream.writeUint8(static_cast<uint8_t>(header->getPayloadLength()));
    if (isFd) {
        uint8_t fdFlags = SOCKETCAN_FD_FDF;
        if (header->getBrs())
            fdFlags |= SOCKETCAN_FD_BRS;
        if (header->getEsi())
            fdFlags |= SOCKETCAN_FD_ESI;
        stream.writeUint8(fdFlags);
        stream.writeUint8(0);
        stream.writeUint8(0);
    }
    else {
        stream.writeUint8(0);
        stream.writeUint8(0);
        uint8_t len8Dlc = (header->getPayloadLength() == 8 && header->getDlc() > 8 && header->getDlc() <= 15)
                ? static_cast<uint8_t>(header->getDlc()) : 0;
        stream.writeUint8(len8Dlc);
    }
}

const Ptr<Chunk> CanFrameHeaderSerializer::deserializeFields(MemoryInputStream& stream, const std::type_info&) const
{
    auto header = makeShared<CanFrameHeader>();
    uint32_t word0 = stream.readUint32Be();
    uint8_t byte4 = stream.readUint8();
    uint8_t byte5 = stream.readUint8();

    if ((byte4 & SOCKETCAN_XL_XLF) != 0) {
        // CAN XL (12 B): word0=prio BE, byte4=flags, byte5=sdt, len LE, af LE
        uint16_t len = stream.readUint16Le();
        uint32_t af = stream.readUint32Le();
        header->setChunkLength(B(12));
        header->setFrameFormat(CAN_XL);
        header->setCanId(word0 & SOCKETCAN_SFF_MASK);
        header->setVcid(static_cast<uint8_t>((word0 >> SOCKETCAN_XL_VCID_OFFSET) & 0xFFU));
        header->setIde(false);
        header->setRtr(false);
        header->setFdf(true);
        header->setXlf(true);
        header->setSec((byte4 & SOCKETCAN_XL_SEC) != 0);
        header->setRrs((byte4 & SOCKETCAN_XL_RRS) != 0);
        header->setSdt(byte5);
        header->setPayloadLength(len);
        header->setDlc(len >= 1 ? static_cast<uint16_t>(len - 1) : 0);
        header->setAf(af);
        return header;
    }

    // Classical CAN or CAN FD (8 B)
    uint8_t byte6 = stream.readUint8();
    uint8_t byte7 = stream.readUint8();
    (void)byte6;
    header->setChunkLength(B(8));
    bool isExt = (word0 & SOCKETCAN_EFF_FLAG) != 0;
    bool isFd = (byte5 & SOCKETCAN_FD_FDF) != 0 || byte4 > 8;
    header->setIde(isExt);
    header->setCanId(isExt ? (word0 & SOCKETCAN_EFF_MASK) : (word0 & SOCKETCAN_SFF_MASK));
    header->setPayloadLength(byte4);

    if (isFd) {
        header->setFrameFormat(isExt ? CAN_FEFF : CAN_FBFF);
        header->setFdf(true);
        header->setBrs((byte5 & SOCKETCAN_FD_BRS) != 0);
        header->setEsi((byte5 & SOCKETCAN_FD_ESI) != 0);
        header->setRtr(false);
        header->setDlc(CanBitTiming::isValidPayloadLength(header->getFrameFormat(), byte4)
                ? CanBitTiming::lengthToDlc(header->getFrameFormat(), byte4) : 0);
    }
    else {
        header->setFrameFormat(isExt ? CAN_CEFF : CAN_CBFF);
        header->setFdf(false);
        header->setRtr((word0 & SOCKETCAN_RTR_FLAG) != 0);
        header->setErr((word0 & SOCKETCAN_ERR_FLAG) != 0);
        header->setDlc((byte4 == 8 && byte7 >= 9 && byte7 <= 15) ? byte7 : byte4);
    }
    return header;
}

} // namespace can
} // namespace inet
