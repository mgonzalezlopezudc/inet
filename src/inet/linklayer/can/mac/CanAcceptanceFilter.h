//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANACCEPTANCEFILTER_H
#define __INET_CANACCEPTANCEFILTER_H

#include <cstdint>
#include <string>
#include <vector>

#include "inet/linklayer/can/common/CanFrameHeader_m.h"

namespace inet {
namespace can {

/**
 * Hardware CAN acceptance filter owned by CanMac.
 * Matches received frames using SocketCAN mask semantics:
 *   (receivedId & mask) == (id & mask)
 * plus optional CAN XL VCID and AF masks.
 * An empty rule list accepts all frames (promiscuous).
 */
class INET_API CanAcceptanceFilter
{
  public:
    struct Rule {
        uint32_t id = 0;
        uint32_t mask = 0;
        bool checkVcid = false;
        uint8_t vcid = 0;
        uint8_t vcidMask = 0xFF;
        bool checkAf = false;
        uint32_t af = 0;
        uint32_t afMask = 0xFFFFFFFFU;
    };

  protected:
    std::vector<Rule> rules;

  public:
    void clear() { rules.clear(); }
    void addRule(const Rule& rule) { rules.push_back(rule); }
    void parseRules(const char *spec);
    bool accepts(const CanFrameHeader& header) const;
    bool isEmpty() const { return rules.empty(); }
};

} // namespace can
} // namespace inet

#endif
