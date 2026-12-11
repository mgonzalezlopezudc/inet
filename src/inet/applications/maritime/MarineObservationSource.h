// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEOBSERVATIONSOURCE_H
#define __INET_MARINEOBSERVATIONSOURCE_H

#include "inet/applications/base/ApplicationBase.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

class INET_API MarineObservationSource : public ApplicationBase, public UdpSocket::ICallback
{
  protected:
    UdpSocket socket;
    cMessage *sendTimer = nullptr;
    Ptr<const BytesChunk> payload;
    L3Address destination;
    int destinationPort = -1;
    uint32_t sourceId = 0;
    uint64_t nextSequence = 0;
    int64_t remaining = 0;
    simtime_t startTime;
    simtime_t sendInterval;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessageWhenUp(cMessage *message) override;
    virtual void handleStartOperation(LifecycleOperation *operation) override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    virtual void socketDataArrived(UdpSocket *socket, Packet *packet) override;
    virtual void socketErrorArrived(UdpSocket *socket, Indication *indication) override;
    virtual void socketClosed(UdpSocket *socket) override;
    virtual void finish() override;

  public:
    virtual ~MarineObservationSource();
};

} // namespace inet

#endif
