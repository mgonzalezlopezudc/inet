// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEVDETERPROFILE_H
#define __INET_MARINEVDETERPROFILE_H

#include "inet/applications/maritime/MarineObservationCodec.h"

namespace inet::maritimevde {

/// M.2092-2 Annex 4 Table 40, using this model's Link ID 17 information block.
inline constexpr int MAX_TER_RECORD_BYTES = 234 - 4 - 13;
inline constexpr int MAX_TER_PAYLOAD_BYTES = MAX_TER_RECORD_BYTES - MarineObservationCodec::HEADER_BYTES;

/**
 * @ingroup maritime_observations
 *
 * Require a positive station identifier of at most nine decimal digits.
 */
inline uint32_t readStationId(const cPar& parameter)
{
    auto value = parameter.intValue();
    if (value <= 0 || value > 999999999)
        throw cRuntimeError("Invalid VDE station ID for %s", parameter.getName());
    return value;
}

} // namespace inet::maritimevde

#endif
