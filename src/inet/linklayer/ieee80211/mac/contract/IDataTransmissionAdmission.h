//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_IDATATRANSMISSIONADMISSION_H
#define __INET_IDATATRANSMISSIONADMISSION_H

#include "inet/common/INETDefs.h"

namespace inet::ieee80211 {

struct DataTransmissionInterval
{
    simtime_t start;
    simtime_t end;
};

struct DataTransmissionExchange
{
    // Offsets from the first PPDU. Include only local transmissions.
    std::vector<DataTransmissionInterval> intervals;
    simtime_t dataAirtime;
};

extern INET_API simsignal_t dataTransmissionAdmissionChangedSignal;

class INET_API IDataTransmissionAdmission
{
  public:
    virtual ~IDataTransmissionAdmission() = default;
    virtual bool isAvailable() const = 0;
    virtual bool canEverAdmit(const DataTransmissionExchange& exchange) const = 0;
    virtual simtime_t getEarliestStart(const DataTransmissionExchange& exchange, simtime_t now) const = 0;
};

} // namespace inet::ieee80211

#endif
