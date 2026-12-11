// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEVDEUDPBINDING_H
#define __INET_MARINEVDEUDPBINDING_H

#include "inet/networklayer/common/L3AddressResolver.h"

namespace inet::maritimevde {

inline L3Address resolveIpv4(const cPar& address)
{
    auto resolved = L3AddressResolver().resolve(address);
    if (resolved.getType() != L3Address::IPv4 || resolved.isUnspecified())
        throw cRuntimeError("Invalid IPv4 address for %s", address.getName());
    return resolved;
}

inline int readPort(const cPar& parameter)
{
    auto port = parameter.intValue();
    if (port <= 0 || port > 65535)
        throw cRuntimeError("Invalid UDP port for %s", parameter.getName());
    return port;
}

} // namespace inet::maritimevde

#endif
