//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_MAPEMSERVICE_H
#define __INET_MAPEMSERVICE_H

#include "inet/applications/its/ItsInfrastructureMessages.h"
#include "inet/common/SimpleModule.h"
#include "inet/transportlayer/contract/btp/BtpSocket.h"

namespace inet {

class INET_API MapemService : public SimpleModule, public BtpSocket::ICallback
{
  protected:
    BtpSocket socket;
    cMessage *repeatTimer = nullptr;
    simtime_t repeatInterval;
    uint32_t stationId = 0;
    std::vector<uint8_t> topology;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *message) override;
    virtual void socketDataArrived(BtpSocket *socket, Packet *packet, const BtpInd& indication) override;
    void submitTopology();

  public:
    static const simsignal_t mapemSubmittedSignal;
    static const simsignal_t mapemReceivedSignal;

    virtual ~MapemService();
    bool publish(its::Mapem message);
    void terminate();
};

} // namespace inet

#endif
