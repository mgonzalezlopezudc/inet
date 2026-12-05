//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANPHY_H
#define __INET_CANPHY_H

#include <set>

#include "inet/common/SimpleModule.h"
#include "inet/linklayer/can/common/CanBitTiming.h"
#include "inet/physicallayer/wired/can/CanSignal_m.h"

namespace inet {
namespace physicallayer {

class INET_API CanPhy : public SimpleModule
{
  protected:
    bps nominalBitrate = bps(500000);
    bps fdDataBitrate = bps(2000000);
    bps xlDataBitrate = bps(10000000);
    can::CanStuffingMode stuffingMode = can::CanStuffingMode::EXACT;
    double bitErrorRate = 0.0;
    std::set<int> errorFrameIndices;
    int txAttemptCount = 0;

  protected:
    virtual void initialize() override;
    virtual void handleMessage(cMessage *msg) override;
    bool shouldInjectError();
};

} // namespace physicallayer
} // namespace inet

#endif
