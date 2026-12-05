//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_IBTPSOCKETSERVICE_H
#define __INET_IBTPSOCKETSERVICE_H

#include "inet/common/INETDefs.h"

namespace inet {

// Registers socket identities on the configured BTP port gates.
class INET_API IBtpSocketService
{
  public:
    virtual ~IBtpSocketService() = default;
    virtual void bindSocket(cGate *inputGate, int port, int socketId) = 0;
    virtual void closeSocket(cGate *inputGate, int socketId) = 0;
};

} // namespace inet

#endif
