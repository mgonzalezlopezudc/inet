// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_JANUSHEADERSERIALIZER_H
#define __INET_JANUSHEADERSERIALIZER_H

#include "inet/common/Protocol.h"
#include "inet/common/packet/Packet.h"
#include "inet/common/packet/serializer/FieldsChunkSerializer.h"
#include "inet/linklayer/janus/JanusHeader_m.h"

namespace inet::janus {

extern INET_API const Protocol janusProtocol;
/**
 * @ingroup maritime_janus
 *
 * Compute the CRC over the 56 information bits, excluding the stored CRC byte.
 */
INET_API uint8_t computeJanusCrc(const JanusHeader& header);
/**
 * @ingroup maritime_janus
 *
 * Read exactly 64 bits and check field widths. Compare the stored CRC with computeJanusCrc()
 * separately.
 */
INET_API Ptr<const JanusHeader> decodeJanusHeader(const Packet& packet);

/**
 * @ingroup maritime_janus
 *
 * Encodes the baseline JANUS header and its CRC for transmission and inspection.
 */
class INET_API JanusHeaderSerializer : public FieldsChunkSerializer
{
  protected:
    virtual void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override;
    virtual const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info& typeInfo) const override;
};

} // namespace inet::janus

#endif
