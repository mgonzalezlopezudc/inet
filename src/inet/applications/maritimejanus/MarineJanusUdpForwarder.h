// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEJANUSUDPFORWARDER_H
#define __INET_MARINEJANUSUDPFORWARDER_H

#include "inet/common/SimpleModule.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet::maritimejanus {

/**
 * @ingroup maritime_observations
 *
 * Submits local JANUS observations to a UDP gateway immediately, with no intermediate queue.
 */
class INET_API MarineJanusUdpForwarder : public SimpleModule, public UdpSocket::ICallback
{
  private:
    UdpSocket socket;
    L3Address destination;
    int destinationPort = -1;

  protected:
    int numInitStages() const override { return NUM_INIT_STAGES; }
    void initialize(int stage) override;
    void handleMessage(cMessage *message) override;
    void socketDataArrived(UdpSocket *, Packet *packet) override { delete packet; }
    void socketErrorArrived(UdpSocket *, Indication *indication) override;
    void socketClosed(UdpSocket *) override {}
};

} // namespace inet::maritimejanus

#endif
