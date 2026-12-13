// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_AISFRAMECODEC_H
#define __INET_AISFRAMECODEC_H

#include "inet/common/packet/chunk/BitsChunk.h"
#include "inet/linklayer/ais/AisMessageSerializer.h"

namespace inet::ais {

constexpr int AIS_BIT_RATE = 9600;
constexpr int AIS_BITS_PER_SLOT = 256;
constexpr int AIS_SLOTS_PER_FRAME = 2250;
extern INET_API const Protocol aisFrameProtocol;

/**
 * @ingroup maritime_ais
 *
 * Convert a count of transmitted bits to airtime at 9600 bits per second.
 */
inline simtime_t aisBitTime(int64_t bits)
{
    return SimTime(double(bits) / AIS_BIT_RATE);
}

/**
 * @ingroup maritime_ais
 *
 * Apply the VHF framing, frame check sequence, bit stuffing and line coding to a logical message.
 */
INET_API Ptr<BitsChunk> encodeAisFrame(const Ptr<const AisMessage>& message);
/**
 * @ingroup maritime_ais
 *
 * Return the decoded message or null if framing, stuffing, checksum or payload validation fails.
 */
INET_API Ptr<const AisMessage> decodeAisFrame(const Packet& frame);
/**
 * @ingroup maritime_ais
 *
 * Check the encoded bit length plus access overhead against the allocated number of slots.
 */
INET_API bool fitsAisSlots(b encodedLength, int slots, bool carrierSense);

} // namespace inet::ais

#endif
