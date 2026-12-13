//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_IBTPSOCKETSERVICE_H
#define __INET_IBTPSOCKETSERVICE_H

#include "inet/common/INETDefs.h"

namespace inet {

/**
 * Service interface implemented by the BTP transport module to bind and unbind BtpSocket instances.
 */
class INET_API IBtpSocketService
{
  public:
    virtual ~IBtpSocketService() = default;

    /**
     * Binds a socket identifier to a configured BTP port and its corresponding upper-layer gate.
     *
     * @param inputGate BTP module input gate connected to the calling socket's output gate.
     * @param port Configured BTP local port number.
     * @param socketId Unique socket identifier assigned by BtpSocket.
     */
    virtual void bindSocket(cGate *inputGate, int port, int socketId) = 0;

    /**
     * Unbinds a previously bound socket identifier from a BTP upper-layer gate.
     *
     * @param inputGate BTP module input gate associated with the socket.
     * @param socketId Unique socket identifier to unbind.
     */
    virtual void closeSocket(cGate *inputGate, int socketId) = 0;
};

} // namespace inet

#endif
