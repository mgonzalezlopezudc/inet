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
 *
 * Matches received frames using SocketCAN mask semantics
 * `(receivedId & mask) == (id & mask)`, with optional CAN XL VCID and
 * acceptance field (AF) masks. An empty rule list operates in promiscuous mode
 * and accepts all frames.
 */
class INET_API CanAcceptanceFilter
{
  public:
    /**
     * Single acceptance filter rule matching CAN identifier and optional CAN XL fields.
     */
    struct Rule {
        uint32_t id = 0;                 ///< Reference CAN identifier (11-bit or 29-bit).
        uint32_t mask = 0;               ///< Bitmask applied to both received and reference CAN identifiers.
        bool checkVcid = false;          ///< True to also filter on the CAN XL Virtual CAN Network ID (VCID).
        uint8_t vcid = 0;                ///< Reference CAN XL VCID value.
        uint8_t vcidMask = 0xFF;         ///< Bitmask applied to the CAN XL VCID comparison.
        bool checkAf = false;            ///< True to also filter on the CAN XL Acceptance Field (AF).
        uint32_t af = 0;                 ///< Reference CAN XL AF value.
        uint32_t afMask = 0xFFFFFFFFU;   ///< Bitmask applied to the CAN XL AF comparison.
    };

  protected:
    std::vector<Rule> rules; ///< Configured list of acceptance rules (empty means accept all).

  public:
    /**
     * Removes all configured filter rules, reverting to promiscuous acceptance.
     */
    void clear() { rules.clear(); }

    /**
     * Appends a single acceptance filter rule to the filter list.
     *
     * @param rule Filter rule to add.
     */
    void addRule(const Rule& rule) { rules.push_back(rule); }

    /**
     * Replaces current rules by parsing a text filter specification.
     *
     * Accepts comma- or semicolon-separated entries of the form `id/mask` or
     * `id/mask@vcid/vcidMask:af/afMask` for CAN XL frames (an omitted mask
     * defaults to an exact-match mask).
     *
     * @param spec Filter specification string (nullptr or empty clears all rules).
     */
    void parseRules(const char *spec);

    /**
     * Evaluates whether a received CAN frame header matches at least one rule.
     *
     * @param header Received frame header to test.
     * @return True if the rule list is empty or if any rule matches @p header.
     */
    bool accepts(const CanFrameHeader& header) const;

    /**
     * Returns whether no filter rules are currently configured.
     *
     * @return True if the filter is empty (promiscuous), false otherwise.
     */
    bool isEmpty() const { return rules.empty(); }
};

} // namespace can
} // namespace inet

#endif
