//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#include "inet/linklayer/can/mac/CanAcceptanceFilter.h"

#include <cstdlib>

namespace inet {
namespace can {

void CanAcceptanceFilter::parseRules(const char *spec)
{
    rules.clear();
    if (spec == nullptr || *spec == '\0')
        return;

    // Format: comma-separated entries of:
    //   "id/mask" (e.g. "0x200/0x7F0")
    //   or "id/mask@vcid/vcidMask:af/afMask" for CAN XL
    cStringTokenizer tok(spec, ",;");
    while (tok.hasMoreTokens()) {
        std::string entry = tok.nextToken();
        // trim whitespace
        auto first = entry.find_first_not_of(" \t");
        if (first == std::string::npos)
            continue;
        auto last = entry.find_last_not_of(" \t");
        entry = entry.substr(first, last - first + 1);

        Rule r;
        std::string idPart = entry;
        std::string xlPart;
        auto atPos = entry.find('@');
        if (atPos != std::string::npos) {
            idPart = entry.substr(0, atPos);
            xlPart = entry.substr(atPos + 1);
        }

        auto slashPos = idPart.find('/');
        if (slashPos != std::string::npos) {
            r.id = static_cast<uint32_t>(std::strtoul(idPart.substr(0, slashPos).c_str(), nullptr, 0));
            r.mask = static_cast<uint32_t>(std::strtoul(idPart.substr(slashPos + 1).c_str(), nullptr, 0));
        }
        else {
            r.id = static_cast<uint32_t>(std::strtoul(idPart.c_str(), nullptr, 0));
            r.mask = 0x1FFFFFFFU;
        }

        if (!xlPart.empty()) {
            std::string vcidPart = xlPart;
            std::string afPart;
            auto colonPos = xlPart.find(':');
            if (colonPos != std::string::npos) {
                vcidPart = xlPart.substr(0, colonPos);
                afPart = xlPart.substr(colonPos + 1);
            }
            if (!vcidPart.empty()) {
                r.checkVcid = true;
                auto s = vcidPart.find('/');
                if (s != std::string::npos) {
                    r.vcid = static_cast<uint8_t>(std::strtoul(vcidPart.substr(0, s).c_str(), nullptr, 0));
                    r.vcidMask = static_cast<uint8_t>(std::strtoul(vcidPart.substr(s + 1).c_str(), nullptr, 0));
                }
                else {
                    r.vcid = static_cast<uint8_t>(std::strtoul(vcidPart.c_str(), nullptr, 0));
                    r.vcidMask = 0xFF;
                }
            }
            if (!afPart.empty()) {
                r.checkAf = true;
                auto s = afPart.find('/');
                if (s != std::string::npos) {
                    r.af = static_cast<uint32_t>(std::strtoul(afPart.substr(0, s).c_str(), nullptr, 0));
                    r.afMask = static_cast<uint32_t>(std::strtoul(afPart.substr(s + 1).c_str(), nullptr, 0));
                }
                else {
                    r.af = static_cast<uint32_t>(std::strtoul(afPart.c_str(), nullptr, 0));
                    r.afMask = 0xFFFFFFFFU;
                }
            }
        }
        rules.push_back(r);
    }
}

bool CanAcceptanceFilter::accepts(const CanFrameHeader& header) const
{
    if (rules.empty())
        return true;

    uint32_t rxId = header.getCanId();
    for (const auto& r : rules) {
        if ((rxId & r.mask) != (r.id & r.mask))
            continue;
        if (r.checkVcid) {
            if (!header.getXlf() || ((header.getVcid() & r.vcidMask) != (r.vcid & r.vcidMask)))
                continue;
        }
        if (r.checkAf) {
            if (!header.getXlf() || ((header.getAf() & r.afMask) != (r.af & r.afMask)))
                continue;
        }
        return true;
    }
    return false;
}

} // namespace can
} // namespace inet
