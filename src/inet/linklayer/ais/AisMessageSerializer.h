// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_AISMESSAGESERIALIZER_H
#define __INET_AISMESSAGESERIALIZER_H

#include "inet/common/Protocol.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/serializer/FieldsChunkSerializer.h"
#include "inet/linklayer/ais/AisMessage_m.h"

namespace inet::ais {

extern INET_API const Protocol aisProtocol;

/**
 * @ingroup maritime_ais
 *
 * Decode one complete Annex 7 payload in logical field order, after removal of VHF framing.
 */
INET_API Ptr<const AisMessage> decodeAisPayload(const Packet& packet);

/**
 * @ingroup maritime_ais
 *
 * Maps AIS message fields to logical payload bits. The VHF codec adds framing and error detection
 * separately.
 */
class INET_API AisMessageSerializer : public FieldsChunkSerializer
{
  protected:
    virtual void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override;
    virtual const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info& typeInfo) const override;
};

} // namespace inet::ais

#endif
