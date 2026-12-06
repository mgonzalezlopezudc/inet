//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SPATEMSERVICE_H
#define __INET_SPATEMSERVICE_H

#include "inet/applications/its/SpatemMessage.h"
#include "inet/common/SimpleModule.h"
#include "inet/transportlayer/contract/btp/BtpSocket.h"

namespace inet {

class INET_API SpatemService : public SimpleModule, public BtpSocket::ICallback
{
  protected:
    BtpSocket socket;
    uint32_t stationId = 0;

    virtual int numInitStages() const override { return NUM_INIT_STAGES; }
    virtual void initialize(int stage) override;
    virtual void handleMessage(cMessage *message) override { socket.processMessage(message); }
    virtual void socketDataArrived(BtpSocket *socket, Packet *packet, const BtpInd& indication) override;

  public:
    static const simsignal_t spatemSubmittedSignal;
    static const simsignal_t spatemReceivedSignal;

    virtual ~SpatemService() { socket.close(); }
    bool publish(its::Spatem message);
};

} // namespace inet

#endif
