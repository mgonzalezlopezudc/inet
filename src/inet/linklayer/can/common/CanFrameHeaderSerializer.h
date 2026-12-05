//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANFRAMEHEADERSERIALIZER_H
#define __INET_CANFRAMEHEADERSERIALIZER_H

#include "inet/common/packet/serializer/FieldsChunkSerializer.h"

namespace inet {
namespace can {

//
// Serializes/deserializes the SocketCAN header prefix (8 B for Classical CAN
// and CAN FD, 12 B for CAN XL) per LINKTYPE_CAN_SOCKETCAN (DLT 227) and
// Linux include/uapi/linux/can.h.
//
class INET_API CanFrameHeaderSerializer : public FieldsChunkSerializer
{
  protected:
    virtual void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override;
    virtual const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info& typeInfo) const override;

  public:
    CanFrameHeaderSerializer() : FieldsChunkSerializer() {}
};

} // namespace can
} // namespace inet

#endif
