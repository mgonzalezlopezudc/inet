// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEVDEUDPBINDING_H
#define __INET_MARINEVDEUDPBINDING_H

#include "inet/networklayer/common/L3AddressResolver.h"

namespace inet::maritimevde {

/**
 * @ingroup maritime_observations
 *
 * Resolve a configured destination and reject unspecified or non-IPv4 addresses.
 */
inline L3Address resolveIpv4(const cPar& address)
{
    auto resolved = L3AddressResolver().resolve(address);
    if (resolved.getType() != L3Address::IPv4 || resolved.isUnspecified())
        throw cRuntimeError("Invalid IPv4 address for %s", address.getName());
    return resolved;
}

/**
 * @ingroup maritime_observations
 *
 * Require a UDP port in the inclusive range 1 to 65535.
 */
inline int readPort(const cPar& parameter)
{
    auto port = parameter.intValue();
    if (port <= 0 || port > 65535)
        throw cRuntimeError("Invalid UDP port for %s", parameter.getName());
    return port;
}

} // namespace inet::maritimevde

#endif
