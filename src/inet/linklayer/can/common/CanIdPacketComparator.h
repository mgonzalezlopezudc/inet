//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANIDPACKETCOMPARATOR_H
#define __INET_CANIDPACKETCOMPARATOR_H

#include "inet/common/packet/Packet.h"

namespace inet {
namespace can {

/**
 * Compares two queued CAN packets by strict ISO 11898-1:2024 on-wire CSMA/CR
 * arbitration priority.
 *
 * Extracts the arbitration key from each packet's CanReq tag, or from its
 * leading CanFrameHeader chunk if already encapsulated.
 *
 * @param packet1 First packet to compare.
 * @param packet2 Second packet to compare.
 * @return Negative if @p packet1 has higher priority (wins arbitration), positive
 *         if @p packet2 has higher priority, or 0 if both have identical priority.
 */
INET_API int compareCanPackets(Packet *packet1, Packet *packet2);

} // namespace can
} // namespace inet

#endif
