//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYFRAMESERIALIZER_H
#define __INET_FLEXRAYFRAMESERIALIZER_H

#include "inet/common/packet/serializer/FieldsChunkSerializer.h"
#include "inet/linklayer/flexray/FlexRayHeader_m.h"

namespace inet::flexray {

/**
 * Identifies a FlexRay communication channel.
 */
enum class FlexRayChannel {
    /// FlexRay Channel A.
    A,
    /// FlexRay Channel B.
    B
};

/**
 * Computes the 11-bit FlexRay header CRC over sync, startup, frame ID, and payload length.
 *
 * @param header FlexRay header whose covered fields are hashed.
 * @return 11-bit FlexRay header CRC value.
 */
uint16_t INET_API computeFlexRayHeaderCrc(const FlexRayHeader& header);

/**
 * Computes the 24-bit FlexRay frame CRC over serialized header and payload bytes.
 *
 * Uses the channel-specific FlexRay CRC initialization vector (`0xFEDCBA` for
 * channel A, `0xABCDEF` for channel B).
 *
 * @param bytes Serialized 5-byte header followed by payload bytes.
 * @param channel Bus channel on which the frame is transmitted or received.
 * @return 24-bit FlexRay frame CRC value.
 */
uint32_t INET_API computeFlexRayFrameCrc(const std::vector<uint8_t>& bytes, FlexRayChannel channel);

/**
 * Serializer for the 5-byte `FlexRayHeader` chunk.
 */
class INET_API FlexRayHeaderSerializer : public FieldsChunkSerializer
{
  protected:
    /**
     * Serializes a `FlexRayHeader` chunk into big-endian wire bit order.
     * @param stream Output bit/byte stream receiving serialized header fields.
     * @param chunk Header chunk instance to serialize.
     */
    void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override;

    /**
     * Deserializes a 5-byte `FlexRayHeader` chunk from @p stream.
     * @param stream Input bit/byte stream containing serialized header fields.
     * @param typeInfo Runtime type descriptor requested by the chunk deserializer.
     * @return Newly allocated `FlexRayHeader` chunk.
     */
    const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info& typeInfo) const override;
};

/**
 * Serializer for the 3-byte `FlexRayTrailer` chunk containing the 24-bit frame CRC.
 */
class INET_API FlexRayTrailerSerializer : public FieldsChunkSerializer
{
  protected:
    /**
     * Serializes a `FlexRayTrailer` chunk into @p stream.
     * @param stream Output bit/byte stream receiving the 24-bit frame CRC.
     * @param chunk Trailer chunk instance to serialize.
     */
    void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override;

    /**
     * Deserializes a 3-byte `FlexRayTrailer` chunk from @p stream.
     * @param stream Input bit/byte stream containing the 24-bit frame CRC.
     * @param typeInfo Runtime type descriptor requested by the chunk deserializer.
     * @return Newly allocated `FlexRayTrailer` chunk.
     */
    const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info& typeInfo) const override;
};

} // namespace inet::flexray

#endif
