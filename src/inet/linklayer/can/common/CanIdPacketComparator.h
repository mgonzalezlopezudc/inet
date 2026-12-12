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
 * arbitration priority, reading CanReq (or CanFrameHeader if already encapsulated).
 */
INET_API int compareCanPackets(Packet *packet1, Packet *packet2);

} // namespace can
} // namespace inet

#endif
