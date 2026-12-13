//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.can.common;

import inet.queueing.queue.PacketQueue;

//
// Latest-value overwrite CAN transmit queue modeling bounded ECU mailbox slots.
//
// Extends ~PacketQueue with key-based frame replacement: when a new packet
// arrives with the same CAN arbitration key (frame format, CAN ID, and RTR
// flag, extracted from its ~CanReq tag or leading ~CanFrameHeader) as one or
// more already-queued packets, those older queued entries are evicted and
// deleted before the new frame is enqueued. Capacity checks account for the
// entries about to be superseded so fresh updates are not blocked by stale data.
//
// @see ~PacketQueue, ~CanInterface, ~CanMac, ~CanReq, ~CanFrameHeader
//
simple CanLatestValueQueue extends PacketQueue
{
    parameters:
        @class(CanLatestValueQueue);
}
