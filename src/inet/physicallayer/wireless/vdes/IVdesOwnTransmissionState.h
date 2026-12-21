// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_IVDESOWNTRANSMISSIONSTATE_H
#define __INET_IVDESOWNTRANSMISSIONSTATE_H

#include "inet/common/INETDefs.h"

namespace inet::physicallayer {

/**
 * @ingroup maritime_vdes
 *
 * Lets a receiving service query local transmitter activity over the reception interval. The
 * equipment coordinator supplies the overlap policy.
 */
class INET_API IVdesOwnTransmissionState
{
  public:
    enum class Service { AIS = 0, ASM = 1, TER = 2, SAT = 3 };

    virtual ~IVdesOwnTransmissionState() = default;
    /**
     * Query the equipment's transmission history over the reception interval using the
     * configured service isolation policy.
     */
    virtual bool impairsReception(Service service, simtime_t start, simtime_t end) const = 0;
};

} // namespace inet::physicallayer

#endif
