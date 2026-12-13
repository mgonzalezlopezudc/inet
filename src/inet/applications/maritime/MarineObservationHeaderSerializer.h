// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEOBSERVATIONHEADERSERIALIZER_H
#define __INET_MARINEOBSERVATIONHEADERSERIALIZER_H

#include "inet/common/packet/serializer/FieldsChunkSerializer.h"

namespace inet {

/**
 * @ingroup maritime_observations
 *
 * Maps the fixed observation header to bytes so the record can cross transports without depending
 * on simulation tags.
 */
class INET_API MarineObservationHeaderSerializer : public FieldsChunkSerializer
{
  protected:
    virtual void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override;
    virtual const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info& typeInfo) const override;
};

} // namespace inet

#endif
