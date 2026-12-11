// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_CHANNELSHA256_H
#define __INET_CHANNELSHA256_H

#include <string>
#include <string_view>

#include "inet/common/INETDefs.h"

namespace inet::physicallayer::channelimport {

// Content digest for the acoustic dataset loader, also exposed to its numerical tests.
INET_API std::string sha256(std::string_view input);

} // namespace inet::physicallayer::channelimport

#endif
