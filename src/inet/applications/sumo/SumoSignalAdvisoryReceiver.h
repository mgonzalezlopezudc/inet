//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_SUMOSIGNALADVISORYRECEIVER_H
#define __INET_SUMOSIGNALADVISORYRECEIVER_H

#include "inet/applications/udpapp/UdpSink.h"
#include "inet/common/ModuleRefByPar.h"
#include "inet/mobility/sumo/SumoMobility.h"

namespace inet {

class INET_API SumoSignalAdvisoryReceiver : public UdpSink
{
  protected:
    ModuleRefByPar<SumoMobility> mobility;
    cMessage *releaseTimer = nullptr;
    double advisorySpeed = 0;
    simtime_t maximumAge;
    simtime_t holdTime;

    virtual void initialize(int stage) override;
    virtual void processPacket(Packet *packet) override;
    virtual void handleMessageWhenUp(cMessage *message) override;
    virtual void processStop() override;
    virtual void handleStopOperation(LifecycleOperation *operation) override;
    virtual void handleCrashOperation(LifecycleOperation *operation) override;
    void releaseOverride();
    void cancelOverride();

  public:
    virtual ~SumoSignalAdvisoryReceiver() override;
};

} // namespace inet

#endif
