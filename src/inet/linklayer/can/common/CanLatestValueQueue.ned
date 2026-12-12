//
// Copyright (C) 2026 OpenSim Ltd.
//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

package inet.linklayer.can.common;

import inet.queueing.queue.PacketQueue;

//
// Latest-value overwrite CAN TX queue modeling bounded mailbox slots.
// When a frame arrives with the same CAN arbitration key (format, ID, RTR)
// as an already-queued frame, the older queued frame is superseded.
//
simple CanLatestValueQueue extends PacketQueue
{
    parameters:
        @class(CanLatestValueQueue);
}
