//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_CANLATESTVALUEQUEUE_H
#define __INET_CANLATESTVALUEQUEUE_H

#include "inet/linklayer/can/common/CanBitTiming.h"
#include "inet/queueing/queue/PacketQueue.h"

namespace inet {
namespace can {

class INET_API CanLatestValueQueue : public queueing::PacketQueue
{
  protected:
    static bool tryExtractKey(const Packet *packet, CanArbitrationKey& key);

  public:
    virtual bool canPushPacket(Packet *packet, const cGate *gate) const override;
    virtual void pushPacket(Packet *packet, const cGate *gate) override;
};

} // namespace can
} // namespace inet

#endif
