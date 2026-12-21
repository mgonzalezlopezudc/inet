// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEBEARERREADINESS_H
#define __INET_MARINEBEARERREADINESS_H

#include <cstdint>
#include <optional>

#include "inet/applications/maritime/MarineBearerSelection.h"

namespace inet::maritimevde {

/**
 * @ingroup maritime_observations
 *
 * Captures availability for one queued record. Keep the next future opportunity even if a
 * bearer is ready now because adaptive selection may reject every ready bearer.
 */
struct MarineBearerReadiness
{
    using BearerId = marineobservation::BearerId;

    // MarineBearerEvent mask bits are independent of BearerId tie-breaking order.
    static constexpr uint8_t UDP_READY = 1;
    static constexpr uint8_t TER_READY = 2;
    static constexpr uint8_t SAT_READY = 4;
    static constexpr uint8_t DTN_READY = 8;

    uint8_t mask = 0;
    std::optional<simtime_t> next;

    MarineBearerReadiness(simtime_t now, std::optional<simtime_t> udp, std::optional<simtime_t> ter,
            std::optional<simtime_t> sat, std::optional<simtime_t> dtn)
    {
        auto consider = [&](std::optional<simtime_t> time, uint8_t bit) {
            if (time == now)
                mask |= bit;
            else if (time && *time > now && (!next || *time < *next))
                next = time;
        };
        consider(udp, UDP_READY);
        consider(ter, TER_READY);
        consider(sat, SAT_READY);
        consider(dtn, DTN_READY);
    }

    bool isReady(BearerId id) const
    {
        switch (id) {
            case BearerId::UDP: return mask & UDP_READY;
            case BearerId::TER: return mask & TER_READY;
            case BearerId::SAT: return mask & SAT_READY;
            case BearerId::DTN: return mask & DTN_READY;
            default: return false;
        }
    }

    std::optional<BearerId> preferred(bool preferVde, bool preferDtn) const
    {
        if (preferDtn && isReady(BearerId::DTN))
            return BearerId::DTN;
        if (preferVde && isReady(BearerId::TER))
            return BearerId::TER;
        for (auto id : {BearerId::UDP, BearerId::TER, BearerId::SAT, BearerId::DTN})
            if (isReady(id))
                return id;
        return std::nullopt;
    }
};

} // namespace inet::maritimevde

#endif
