//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_GEONETWORKINGHEADERSERIALIZER_H
#define __INET_GEONETWORKINGHEADERSERIALIZER_H

#include "inet/common/packet/serializer/FieldsChunkSerializer.h"
#include "inet/networklayer/geonetworking/GeoNetworkingBasicHeader_m.h"

namespace inet {

class INET_API GeoNetworkingHeaderSerializer : public FieldsChunkSerializer
{
  protected:
    virtual void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override;
    virtual const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info& type) const override;

    static void writePosition(MemoryOutputStream& stream, const GeoNetworkingLongPositionVector& position);
    static GeoNetworkingLongPositionVector readPosition(MemoryInputStream& stream);
};

} // namespace inet

#endif
