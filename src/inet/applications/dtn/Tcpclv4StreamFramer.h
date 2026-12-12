// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_TCPCLV4STREAMFRAMER_H
#define __INET_TCPCLV4STREAMFRAMER_H

#include <optional>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::dtn {

// Finds one RFC 9174 message boundary without consuming bytes or interpreting session state.
class INET_API Tcpclv4StreamFramer
{
  private:
    size_t maxSegmentBytes;
    size_t maxExtensionBytes;

  public:
    Tcpclv4StreamFramer(size_t maxSegmentBytes, size_t maxExtensionBytes);
    static std::optional<size_t> contactLength(const std::vector<uint8_t>& bytes);
    std::optional<size_t> messageLength(const std::vector<uint8_t>& bytes) const;
};

} // namespace inet::dtn

#endif
