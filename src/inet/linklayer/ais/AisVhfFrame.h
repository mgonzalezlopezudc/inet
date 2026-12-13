// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_AISVHFFRAME_H
#define __INET_AISVHFFRAME_H

#include "inet/common/packet/chunk/BitsChunk.h"

namespace inet::ais {

/**
 * @ingroup maritime_ais
 *
 * Stores VHF wire bits and decodes them on demand for packet inspection.
 */
class INET_API AisVhfFrame : public BitsChunk
{
  public:
    AisVhfFrame() = default;
    explicit AisVhfFrame(const BitsChunk& frame) : BitsChunk(frame) {}

    virtual AisVhfFrame *dup() const override { return new AisVhfFrame(*this); }
    virtual const Ptr<Chunk> dupShared() const override { return makeShared<AisVhfFrame>(*this); }
    /** Return a temporary decoded view or null if the frame is incomplete, damaged or invalid. */
    const ChunkTemporarySharedPtr *getDecodedMessage() const;
};

} // namespace inet::ais

#endif
