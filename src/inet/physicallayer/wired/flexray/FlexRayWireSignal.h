//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

#ifndef __INET_FLEXRAYWIRESIGNAL_H
#define __INET_FLEXRAYWIRESIGNAL_H

#include "inet/clock/contract/ClockTime.h"
#include "inet/common/packet/Packet.h"

namespace inet::flexray {

// An encoded communication element or a driven-low interval. An active star
// forwarding a frame already in progress advances the offset into its encoding.
class INET_API FlexRayWireSignal : public cPacket
{
  public:
    std::vector<bool> bits;
    int tssBits = 0;
    int frameEndBit = 0;
    bool dynamic = false;
    simtime_t encodingDuration;
    simtime_t encodingOffset;

    explicit FlexRayWireSignal(const char *name = nullptr) : cPacket(name) { setSchedulingPriority(-20); }
    FlexRayWireSignal *dup() const override { return new FlexRayWireSignal(*this); }
    bool isFrame() const { return tssBits != 0; }
};

class FlexRayPhyCommand : public cPacket
{
  public:
    enum Kind { FRAME, LOW, ABORT, ENABLE_DRIVER, CONFIGURE_WAKEUP, STOP_WAKEUP_MONITOR };
    Kind command;
    int tssBits = 0;
    int ignoreAfterTx = 0;
    bool dynamic = false;
    int lowBits = 0;
    clocktime_t stopTime;
    bool monitorCollision = false;
    int wakeupRxLow = 40;
    int wakeupRxIdle = 40;
    int wakeupRxWindow = 480;
    int casRxLowMax = 97;

    explicit FlexRayPhyCommand(Kind command) : cPacket("flexRayPhyCommand"), command(command) {}
    FlexRayPhyCommand *dup() const override { return new FlexRayPhyCommand(*this); }
};

class FlexRayPhyEvent : public cPacket
{
  public:
    enum Kind { START, REFERENCE, HEADER, DECODED, ERROR, FRAME_SENT, IDLE_START, IDLE, THRESHOLD, DTS, LOW_END, REMOTE_WAKEUP, WAKEUP_PATTERN, WAKEUP_COLLISION, CAS };
    Kind event;
    simtime_t start;
    clocktime_t reference;
    const char *reason = nullptr;

    explicit FlexRayPhyEvent(Kind event) : cPacket("flexRayPhyEvent"), event(event) { setSchedulingPriority(-5); }
    FlexRayPhyEvent *dup() const override { return new FlexRayPhyEvent(*this); }
};

} // namespace inet::flexray

#endif
