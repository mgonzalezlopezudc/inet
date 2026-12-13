// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ASMFRAMECODEC_H
#define __INET_ASMFRAMECODEC_H

#include "inet/common/Protocol.h"
#include "inet/common/packet/Packet.h"
#include "inet/linklayer/vdes/asm/AsmDeliveryMessage_m.h"
#include "inet/linklayer/vdes/asm/AsmMessage_m.h"
#include "inet/linklayer/vdes/asm/AsmMitdmaMessage_m.h"

namespace inet::vdes::asm_ {

extern INET_API const Protocol asmProtocol;

/**
 * @ingroup maritime_vdes
 *
 * Encode a Link ID 1 broadcast with a leading Link ID octet followed by the information block.
 */
INET_API Ptr<BytesChunk> encodeAsmFrame(const Ptr<const AsmBroadcastMessage>& message);
/**
 * @ingroup maritime_vdes
 *
 * Return null if the Link ID, length, CRC, fields or padding fail validation.
 */
INET_API Ptr<const AsmBroadcastMessage> decodeAsmFrame(const Packet& packet);
/**
 * @ingroup maritime_vdes
 *
 * Encode fixed allocation information using Link ID 5.
 */
INET_API Ptr<BytesChunk> encodeAsmFatdmaFrame(const Ptr<const AsmFatdmaMessage>& message);
/**
 * @ingroup maritime_vdes
 *
 * Validate a Link ID 5 frame before reading fixed allocations.
 */
INET_API Ptr<const AsmFatdmaMessage> decodeAsmFatdmaFrame(const Packet& packet);
/**
 * @ingroup maritime_vdes
 *
 * Return the available payload in bits after framing and optional addressing overhead.
 */
INET_API int getAsmMitdmaCapacity(uint8_t linkId, bool addressed = false);
/**
 * @ingroup maritime_vdes
 *
 * Encode a reservation-bearing message for the specified Link ID.
 */
INET_API Ptr<BytesChunk> encodeAsmMitdmaFrame(uint8_t linkId, const Ptr<const AsmMitdmaMessage>& message);
/**
 * @ingroup maritime_vdes
 *
 * Read the Link ID from the frame before decoding reservation state.
 */
INET_API Ptr<const AsmMitdmaMessage> decodeAsmMitdmaFrame(const Packet& packet);
/**
 * @ingroup maritime_vdes
 *
 * Return the payload capacity in bits for the selected Link ID and delivery header.
 */
INET_API int getAsmDeliveryCapacity(uint8_t linkId, uint8_t messageId);
/**
 * @ingroup maritime_vdes
 *
 * Pack an addressed or geographic message into the selected information block.
 */
INET_API Ptr<BytesChunk> encodeAsmDeliveryFrame(uint8_t linkId, const Ptr<const AsmDeliveryMessage>& message);
/**
 * @ingroup maritime_vdes
 *
 * Decode the delivery header and data only after validating the frame.
 */
INET_API Ptr<const AsmDeliveryMessage> decodeAsmDeliveryFrame(const Packet& packet);

} // namespace inet::vdes::asm_

#endif
