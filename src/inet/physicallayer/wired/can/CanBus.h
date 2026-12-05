//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANBUS_H
#define __INET_CANBUS_H

#include <map>
#include <vector>

#include "inet/common/SimpleModule.h"
#include "inet/physicallayer/wired/can/CanSignal_m.h"

namespace inet {
namespace physicallayer {

class INET_API CanBus : public SimpleModule
{
  protected:
    enum class BusPhase {
        IDLE,
        ARBITRATION,
        DATA,
        ERROR_OVERLOAD,
        IFS
    };

    BusPhase phase = BusPhase::IDLE;
    simtime_t arbitrationWindow = SIMTIME_ZERO;
    bps nominalBitrate = bps(500000);

    std::vector<bool> portActive;
    std::map<int, CanSignal *> pendingBids;

    int activeWinnerPort = -1;
    CanSignal *activeFrame = nullptr;
    simtime_t errorFlagStartTime = SIMTIME_ZERO;
    simtime_t errorDominantEndTime = SIMTIME_ZERO;

    cMessage *arbTimer = nullptr;
    cMessage *frameEndTimer = nullptr;
    cMessage *errorAbortTimer = nullptr;
    cMessage *errorEndTimer = nullptr;
    cMessage *ifsTimer = nullptr;

    static simsignal_t packetReceivedSignal;

  protected:
    virtual void initialize() override;
    virtual void handleMessage(cMessage *msg) override;
    virtual ~CanBus();

    void handleArbitrationBid(int portIdx, CanSignal *sig);
    void handleErrorOrOverloadSignal(int portIdx, CanSignal *sig);
    void resolveArbitration();
    void finishDataFrame();
    void startErrorOrOverload(bool isOverload, bool activeFlag, bps bitrate);
    void finishErrorOrOverload();
    void startIfs(simtime_t ifsDuration);
    void finishIfs();
    void sendControlToPort(int portIdx, CanSignalType type);
    void broadcastControl(CanSignalType type, int excludePort = -1);
    int countActivePeers(int excludePort) const;
    void clearPendingBids();
};

} // namespace physicallayer
} // namespace inet

#endif
