// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_CHANNELSHA256_H
#define __INET_CHANNELSHA256_H

#include <string>
#include <string_view>

#include "inet/common/INETDefs.h"

namespace inet::physicallayer::channelimport {

/**
 * @ingroup maritime_acoustic
 *
 * Return the content digest used to check an imported acoustic dataset.
 */
INET_API std::string sha256(std::string_view input);

} // namespace inet::physicallayer::channelimport

#endif
