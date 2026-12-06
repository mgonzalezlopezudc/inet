//
// SPDX-License-Identifier: LGPL-3.0-or-later
//

import inet.common.TagBase;

namespace inet;

// The absolute simulation time at which an unaggregated outgoing packet expires
// while waiting for the local link layer to start transmitting it.
class TransmissionDeadlineReq extends TagBase
{
    simtime_t deadline;
}
