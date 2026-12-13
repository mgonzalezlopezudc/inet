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

/**
 * Serializes and deserializes CanFrameHeader chunks in SocketCAN wire format.
 *
 * Uses an 8-byte prefix for Classical CAN and CAN FD (`struct can_frame` /
 * `struct canfd_frame`) and a 12-byte prefix for CAN XL (`struct canxl_frame`)
 * in accordance with `LINKTYPE_CAN_SOCKETCAN` (DLT 227) and Linux
 * `include/uapi/linux/can.h`.
 */
class INET_API CanFrameHeaderSerializer : public FieldsChunkSerializer
{
  protected:
    /**
     * Serializes a CanFrameHeader chunk into SocketCAN byte order.
     *
     * @param stream Output memory stream receiving the encoded header bytes.
     * @param chunk CanFrameHeader instance to serialize.
     */
    virtual void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override;

    /**
     * Deserializes a SocketCAN header prefix into a CanFrameHeader chunk.
     *
     * @param stream Input memory stream positioned at the start of the header.
     * @param typeInfo Requested concrete chunk type information (unused).
     * @return Deserialized CanFrameHeader chunk.
     */
    virtual const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info& typeInfo) const override;

  public:
    /**
     * Constructs a CanFrameHeaderSerializer instance.
     */
    CanFrameHeaderSerializer() : FieldsChunkSerializer() {}
};

} // namespace can
} // namespace inet

#endif
