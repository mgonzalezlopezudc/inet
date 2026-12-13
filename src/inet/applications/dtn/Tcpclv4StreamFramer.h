// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_TCPCLV4STREAMFRAMER_H
#define __INET_TCPCLV4STREAMFRAMER_H

#include <optional>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::dtn {

/**
 * @ingroup maritime_dtn
 *
 * Finds one RFC 9174 message boundary without consuming input or interpreting session state. Keep
 * incomplete bytes for the next read. An invalid type or excessive length raises an exception.
 */
class INET_API Tcpclv4StreamFramer
{
  private:
    size_t maxSegmentBytes;
    size_t maxExtensionBytes;

  public:
    Tcpclv4StreamFramer(size_t maxSegmentBytes, size_t maxExtensionBytes);
    /** Return the six-byte contact header length when complete. Invalid magic raises an exception. */
    static std::optional<size_t> contactLength(const std::vector<uint8_t>& bytes);
    /** Return the size in bytes of the first complete message, or no value if more input is needed. */
    std::optional<size_t> messageLength(const std::vector<uint8_t>& bytes) const;
};

} // namespace inet::dtn

#endif
