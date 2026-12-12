// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_ACOUSTICFAMAFRAMECODEC_H
#define __INET_ACOUSTICFAMAFRAMECODEC_H

#include "inet/common/Protocol.h"
#include "inet/common/packet/Packet.h"
#include "inet/linklayer/acousticfama/AcousticFamaHeader_m.h"

namespace inet {

extern INET_API const Protocol acousticFamaProtocol;

// Appends the FCS to the MAC header and optional DATA already in the packet.
INET_API void appendAcousticFamaFcs(Packet& packet);

// Validates the entire MAC frame without moving packet offsets or retaining ownership.
INET_API Ptr<const AcousticFamaHeader> readAcousticFamaFrame(const Packet& packet);

// Validates the version-2 DATA identity prefix without relying on the full-frame CRC.
INET_API Ptr<const AcousticFamaHeader> readAcousticFamaIdentity(const Packet& packet);

} // namespace inet

#endif
