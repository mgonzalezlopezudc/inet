//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANPROTOCOL_H
#define __INET_CANPROTOCOL_H

#include "inet/common/Protocol.h"

namespace inet {
namespace can {

/**
 * Protocol identity for the Controller Area Network (CAN) data link layer
 * (ISO 11898-1:2024: Classical CAN, CAN FD, and CAN XL).
 * Self-registers in inet::Protocol without modifying core Protocol.h.
 */
extern const Protocol protocol;

} // namespace can
} // namespace inet

#endif
