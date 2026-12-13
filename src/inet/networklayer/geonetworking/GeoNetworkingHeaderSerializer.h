//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_GEONETWORKINGHEADERSERIALIZER_H
#define __INET_GEONETWORKINGHEADERSERIALIZER_H

#include "inet/common/packet/serializer/FieldsChunkSerializer.h"
#include "inet/networklayer/geonetworking/GeoNetworkingBasicHeader_m.h"

namespace inet {

/**
 * Serializes and deserializes ETSI GeoNetworking Basic, Common, Beacon, SHB, and GBC headers.
 */
class INET_API GeoNetworkingHeaderSerializer : public FieldsChunkSerializer
{
  protected:
    /**
     * Writes a GeoNetworking header chunk in wire format to the output stream.
     *
     * @param stream Destination byte stream.
     * @param chunk Header chunk to serialize.
     */
    virtual void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override;

    /**
     * Reads a GeoNetworking header chunk of the requested type from the input stream.
     *
     * @param stream Source byte stream.
     * @param type Runtime type_info of the GeoNetworking header chunk to construct.
     * @return Deserialized header chunk.
     */
    virtual const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info& type) const override;

    /**
     * Serializes a GeoNetworking 24-byte Long Position Vector to the output stream.
     *
     * @param stream Destination byte stream.
     * @param position Long position vector to encode.
     */
    static void writePosition(MemoryOutputStream& stream, const GeoNetworkingLongPositionVector& position);

    /**
     * Deserializes a GeoNetworking 24-byte Long Position Vector from the input stream.
     *
     * @param stream Source byte stream.
     * @return Decoded long position vector.
     */
    static GeoNetworkingLongPositionVector readPosition(MemoryInputStream& stream);
};

} // namespace inet

#endif
