//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYFRAMESERIALIZER_H
#define __INET_FLEXRAYFRAMESERIALIZER_H

#include "inet/common/packet/serializer/FieldsChunkSerializer.h"
#include "inet/linklayer/flexray/FlexRayHeader_m.h"

namespace inet::flexray {

enum class FlexRayChannel { A, B };

uint16_t INET_API computeFlexRayHeaderCrc(const FlexRayHeader& header);
uint32_t INET_API computeFlexRayFrameCrc(const std::vector<uint8_t>& bytes, FlexRayChannel channel);

class INET_API FlexRayHeaderSerializer : public FieldsChunkSerializer
{
  protected:
    void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override;
    const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info& typeInfo) const override;
};

class INET_API FlexRayTrailerSerializer : public FieldsChunkSerializer
{
  protected:
    void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override;
    const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info& typeInfo) const override;
};

} // namespace inet::flexray

#endif
