// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDETERFRAMECODEC_H
#define __INET_VDETERFRAMECODEC_H

#include "inet/common/Protocol.h"
#include "inet/common/packet/Packet.h"
#include "inet/linklayer/vdes/ter/VdeTerMessage_m.h"

namespace inet::vdes::ter {

extern INET_API const Protocol vdeTerProtocol;

/**
 * @ingroup maritime_ter
 *
 * Pack one terrestrial message using the capacity of the selected Link ID.
 */
INET_API Ptr<BytesChunk> encodeVdeTerFrame(uint8_t linkId, const Ptr<const VdeTerMessage>& message);
/**
 * @ingroup maritime_ter
 *
 * Return null unless the frame contains exactly one valid message. Use decodeVdeTerFrames() for
 * combined messages.
 */
INET_API Ptr<const VdeTerMessage> decodeVdeTerFrame(const Packet& packet);
/**
 * @ingroup maritime_ter
 *
 * Encode one message or a supported pair in order. Unsupported combinations and oversized blocks
 * raise an error.
 */
INET_API Ptr<BytesChunk> encodeVdeTerFrames(uint8_t linkId, const std::vector<Ptr<const VdeTerMessage>>& messages);
/**
 * @ingroup maritime_ter
 *
 * Return messages in wire order, or an empty vector if validation fails.
 */
INET_API std::vector<Ptr<const VdeTerMessage>> decodeVdeTerFrames(const Packet& packet);

} // namespace inet::vdes::ter

#endif
