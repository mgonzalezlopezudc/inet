// SPDX-License-Identifier: LGPL-3.0-or-later

#ifndef __INET_MARINEOBSERVATIONSINK_H
#define __INET_MARINEOBSERVATIONSINK_H

#include <map>

#include "inet/applications/base/ApplicationBase.h"
#include "inet/common/packet/chunk/BytesChunk.h"
#include "inet/transportlayer/contract/udp/UdpSocket.h"

namespace inet {

class INET_API MarineObservationSink : public ApplicationBase, public UdpSocket::ICallback
{
  protected:
    UdpSocket socket;
    std::map<std::pair<uint32_t, uint64_t>, Ptr<const BytesChunk>> firstRecords;
    int maxPayloadBytes = 0;
    int64_t uniquePayloadBytes = 0;
    int64_t received = 0;
    int64_t duplicates = 0;
    int64_t conflicts = 0;
    int64_t malformed = 0;
    bool accepting = false;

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
};

} // namespace inet

#endif
