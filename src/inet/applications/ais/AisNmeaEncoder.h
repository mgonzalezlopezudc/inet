// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_AISNMEAENCODER_H
#define __INET_AISNMEAENCODER_H

#include <string>
#include <vector>

#include "inet/common/INETDefs.h"

namespace inet::ais {

/**
 * @ingroup maritime_ais
 *
 * Converts logical AIS payload bits to checksummed NMEA sentences. Pass the message before VHF
 * framing so flags and stuffing stay out of the text.
 */
class INET_API AisNmeaEncoder
{
  public:
    /**
     * Encode 1 to 3240 bits as AIVDO for own traffic or AIVDM for received traffic. Channel must be
     * A or B and sequenceId must be 0 to 9. Each returned sentence includes its checksum and CRLF.
     */
    static std::vector<std::string> encode(const std::vector<bool>& bits, bool own, char channel, int sequenceId);
};

} // namespace inet::ais

#endif
