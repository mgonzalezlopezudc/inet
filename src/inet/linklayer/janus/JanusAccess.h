// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_JANUSACCESS_H
#define __INET_JANUSACCESS_H

#include "inet/common/INETDefs.h"

namespace inet::janus {

inline constexpr int contentionLimit = 8;

/**
 * @ingroup maritime_janus
 *
 * Return the access probability for a contention count starting at one and strictly below
 * contentionLimit.
 */
inline double janusAccessProbability(int contentionCount)
{
    ASSERT(contentionCount >= 1 && contentionCount < contentionLimit);
    return contentionCount <= 4 ? 1 / (1 + std::ldexp(1.0, contentionCount - 2)) : 0.2;
}

} // namespace inet::janus

#endif
