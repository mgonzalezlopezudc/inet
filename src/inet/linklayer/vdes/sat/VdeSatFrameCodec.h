// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESATFRAMECODEC_H
#define __INET_VDESATFRAMECODEC_H

#include "inet/common/Protocol.h"
#include "inet/common/packet/Packet.h"
#include "inet/linklayer/vdes/sat/VdeSatMessage_m.h"

namespace inet::vdes::sat {

extern INET_API const Protocol vdeSatProtocol;

/**
 * @ingroup maritime_sat
 *
 * Reject unsupported message and Link ID combinations or a message larger than its information
 * block.
 */
INET_API Ptr<BytesChunk> encodeVdeSatFrame(uint8_t linkId, const Ptr<const VdeSatMessage>& message);
/**
 * @ingroup maritime_sat
 *
 * Validate the received block against the supplied Link ID and return null on decode failure.
 */
INET_API Ptr<const VdeSatMessage> decodeVdeSatFrame(uint8_t linkId, const Packet& packet);

/** Inspect a block without PHY metadata. Reception decisions must supply the actual Link ID. */
INET_API Ptr<const VdeSatMessage> decodeVdeSatFrame(const Packet& packet);

} // namespace inet::vdes::sat

#endif
