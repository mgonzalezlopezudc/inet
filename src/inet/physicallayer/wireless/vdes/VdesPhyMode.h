// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VDESPHYMODE_H
#define __INET_VDESPHYMODE_H

#include "inet/common/Units.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_vdes
 *
 * Associates a VDES Link ID with its information capacity, occupied bandwidth and burst timing.
 * Airtime follows symbol count and rate, while scheduling uses slots.
 */
struct INET_API VdesPhyMode
{
    uint8_t linkId;
    units::values::Hz bandwidth;
    int informationBytes;
    int symbolRate;
    int symbols;
    int slots;

    /**
     * Compute burst airtime from symbol count and symbol rate, including ramp and training
     * symbols.
     */
    simtime_t getDuration() const { return SimTime(symbols) / symbolRate; }
};

/**
 * @ingroup maritime_vdes
 *
 * Look up burst timing and information block size by Link ID. Unsupported IDs raise a runtime
 * error.
 */
INET_API const VdesPhyMode& getVdesPhyMode(uint8_t linkId);

} // namespace inet::physicallayer

#endif
