// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_VBFHOP_H
#define __INET_VBFHOP_H

#include <array>
#include <cstdint>
#include <optional>

#include "inet/common/INETDefs.h"

namespace inet {

/**
 * @ingroup maritime_underwater
 *
 * Geometry of a received VBF hop. An in-pipe copy can contribute to suppression
 * or reach the target even when the listener cannot relay it.
 */
struct INET_API VbfHop
{
    using Position = std::array<int64_t, 3>;

    bool canRelay;
    long double suitability;
    long double distanceMm;

    /**
     * Return no value outside radio range or the finite pipe. Coordinates are
     * validated millimetres. Neither the source nor the forwarder may be the target.
     */
    static std::optional<VbfHop> evaluate(const Position& source, const Position& forwarder, const Position& target,
            const Position& local, int64_t rangeMm, int64_t pipeRadiusMm, bool hopByHop);
};

} // namespace inet

#endif
