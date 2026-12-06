//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_IDATATRANSMISSIONREPETITION_H
#define __INET_IDATATRANSMISSIONREPETITION_H

#include "inet/common/INETDefs.h"

namespace inet {

class Packet;

namespace ieee80211 {

// Optional capability of an ITx that can send multiple PPDUs for one DATA frame.
class INET_API IDataTransmissionRepetition
{
  public:
    virtual ~IDataTransmissionRepetition() = default;

    // Number of additional PPDUs after the original DATA PPDU.
    virtual int getDataRepetitionCount(const Packet *packet) const = 0;
};

} // namespace ieee80211
} // namespace inet

#endif
