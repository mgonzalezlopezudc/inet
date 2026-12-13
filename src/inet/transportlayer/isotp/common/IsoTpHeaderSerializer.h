//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_ISOTPHEADERSERIALIZER_H
#define __INET_ISOTPHEADERSERIALIZER_H

#include "inet/common/packet/serializer/FieldsChunkSerializer.h"

namespace inet {
namespace isotp {

/**
 * Serializes and deserializes ISO 15765-2 (ISO-TP) Protocol Control
 * Information (PCI) headers.
 *
 * Supports Single Frame (SF, 4-bit and 8-bit escape length), First Frame (FF,
 * 12-bit and 32-bit escape length), Consecutive Frame (CF), Flow Control (FC),
 * and optional leading extended-addressing target address bytes.
 */
class INET_API IsoTpHeaderSerializer : public FieldsChunkSerializer
{
  protected:
    /**
     * Serializes an IsoTpHeader chunk into ISO 15765-2 wire format.
     *
     * @param stream Output memory stream receiving the encoded PCI bytes.
     * @param chunk IsoTpHeader chunk to serialize.
     */
    virtual void serializeFields(MemoryOutputStream& stream, const Ptr<const Chunk>& chunk) const override;

    /**
     * Deserializes an ISO 15765-2 PCI header from an input byte stream.
     *
     * Marks the returned chunk incomplete or incorrect if the stream ends
     * prematurely or carries an invalid PCI nibble.
     *
     * @param stream Input memory stream positioned at the start of the ISO-TP header.
     * @param typeInfo Requested concrete chunk type information (unused).
     * @return Deserialized IsoTpHeader chunk.
     */
    virtual const Ptr<Chunk> deserializeFields(MemoryInputStream& stream, const std::type_info& typeInfo) const override;

  public:
    /**
     * Constructs an IsoTpHeaderSerializer instance.
     */
    IsoTpHeaderSerializer() : FieldsChunkSerializer() {}
};

} // namespace isotp
} // namespace inet

#endif
