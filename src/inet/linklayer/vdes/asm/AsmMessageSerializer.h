// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ASMMESSAGESERIALIZER_H
#define __INET_ASMMESSAGESERIALIZER_H

#include "inet/common/packet/serializer/FieldsChunkSerializer.h"
#include "inet/linklayer/vdes/asm/AsmMessage_m.h"

namespace inet::vdes::asm_ {

/**
 * @ingroup maritime_vdes
 *
 * Encodes the fields of a broadcast ASM message before the frame codec adds link information.
 */
class INET_API AsmMessageSerializer : public FieldsChunkSerializer
{
  public:
    static constexpr int HEADER_BITS = 56;
    static constexpr int APPLICATION_ID_BITS = 16;
    static constexpr int MAX_APPLICATION_BITS = 296;

    virtual void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override;
    virtual const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info& typeInfo) const override;
};

/**
 * @ingroup maritime_vdes
 *
 * Encodes fixed slot reservations that other stations use when selecting transmission
 * opportunities.
 */
class INET_API AsmFatdmaMessageSerializer : public FieldsChunkSerializer
{
  public:
    virtual void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override;
    virtual const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info& typeInfo) const override;
};

} // namespace inet::vdes::asm_

#endif
